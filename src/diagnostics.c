#include "diagnostics.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DELIM_STACK 1024
#define MAX_REPORTED_LINES 4096

typedef struct {
    char ch;
    int line;
    int col;
    int reported;
} DelimEntry;

typedef struct StrNode {
    char *str;
    struct StrNode *next;
} StrNode;

typedef struct {
    int active;
    int line;
    int col;
    char *message;
    TokenInfo prev;
    TokenInfo curr;
} PendingError;

/* Module state */
static char *g_filename = NULL;
static char **g_lines = NULL;
static int g_line_count = 0;
static int g_line_cap = 0;

static StrNode *g_str_pool = NULL;

static TokenInfo g_prev_tok = {0, 0, 0, NULL};
static TokenInfo g_curr_tok = {0, 0, 0, NULL};
static int g_prev_tok_id = 0;
static int g_curr_tok_id = 0;

static DelimEntry g_delim_stack[MAX_DELIM_STACK];
static int g_delim_top = 0;

static int g_lex_errors = 0;
static int g_syntax_errors = 0;
static int g_warnings = 0;

static int g_reported_syntax_lines[MAX_REPORTED_LINES];
static int g_reported_syntax_count = 0;
static int g_reported_lex_lines[MAX_REPORTED_LINES];
static int g_reported_lex_count = 0;

static PendingError g_pending = {0, 0, 0, NULL, {0, 0, 0, NULL}, {0, 0, 0, NULL}};

/* ---------- Internal helpers ---------- */

static char *xstrdup(const char *s)
{
    if (!s) {
        return NULL;
    }
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1);
    if (!copy) {
        fprintf(stderr, "Fatal error: out of memory.\n");
        exit(2);
    }
    memcpy(copy, s, len + 1);
    return copy;
}

static void record_reported_line(int line, DiagKind kind)
{
    if (line <= 0) {
        return;
    }
    if (kind == DIAG_SYNTAX) {
        for (int i = 0; i < g_reported_syntax_count; i++) {
            if (g_reported_syntax_lines[i] == line) {
                return;
            }
        }
        if (g_reported_syntax_count < MAX_REPORTED_LINES) {
            g_reported_syntax_lines[g_reported_syntax_count++] = line;
        }
    } else if (kind == DIAG_LEXICAL) {
        for (int i = 0; i < g_reported_lex_count; i++) {
            if (g_reported_lex_lines[i] == line) {
                return;
            }
        }
        if (g_reported_lex_count < MAX_REPORTED_LINES) {
            g_reported_lex_lines[g_reported_lex_count++] = line;
        }
    }
}

static void add_source_line(const char *start, size_t len)
{
    /* Strip trailing \r if present */
    while (len > 0 && start[len - 1] == '\r') {
        len--;
    }
    if (g_line_count == g_line_cap) {
        int new_cap = (g_line_cap == 0) ? 64 : g_line_cap * 2;
        char **tmp = (char **)realloc(g_lines, (size_t)new_cap * sizeof(char *));
        if (!tmp) {
            fprintf(stderr, "Fatal error: out of memory.\n");
            exit(2);
        }
        g_lines = tmp;
        g_line_cap = new_cap;
    }
    char *line = (char *)malloc(len + 1);
    if (!line) {
        fprintf(stderr, "Fatal error: out of memory.\n");
        exit(2);
    }
    if (len > 0) {
        memcpy(line, start, len);
    }
    line[len] = '\0';
    g_lines[g_line_count++] = line;
}

static void split_buffer_into_lines(const char *buf, size_t len)
{
    const char *p = buf;
    const char *end = buf + len;
    const char *line_start = p;

    while (p < end) {
        if (*p == '\n') {
            add_source_line(line_start, (size_t)(p - line_start));
            line_start = p + 1;
        }
        p++;
    }
    if (line_start < end || len == 0) {
        if (len > 0) {
            add_source_line(line_start, (size_t)(end - line_start));
        }
    }
}

static int read_stream_to_buffer(FILE *fp, char **out_buf, size_t *out_len)
{
    size_t cap = 4096;
    size_t len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) {
        return -1;
    }

    size_t nread;
    while ((nread = fread(buf + len, 1, cap - len - 1, fp)) > 0) {
        len += nread;
        if (cap - len - 1 < 1024) {
            cap *= 2;
            char *tmp = (char *)realloc(buf, cap);
            if (!tmp) {
                free(buf);
                return -1;
            }
            buf = tmp;
        }
    }
    if (ferror(fp)) {
        free(buf);
        return -1;
    }
    buf[len] = '\0';
    *out_buf = buf;
    *out_len = len;
    return 0;
}

static void print_source_snippet(int line, int col)
{
    const char *text = diag_get_line(line);
    if (!text) {
        return;
    }
    if (col < 1) {
        col = 1;
    }
    size_t len = strlen(text);

    fprintf(stderr, " %4d | %s\n", line, text);
    fprintf(stderr, "      | ");
    /* Preserve tab alignment while clamping caret position */
    int target = col - 1;
    if (target > (int)len + 1) {
        target = (int)len + 1;
    }
    for (int i = 0; i < target; i++) {
        if (i < (int)len && text[i] == '\t') {
            fputc('\t', stderr);
        } else {
            fputc(' ', stderr);
        }
    }
    fputs("^\n", stderr);
}

static void emit_diagnostic(DiagKind kind,
                            int line, int col,
                            const char *title,
                            const char *explanation,
                            const char *suggestion)
{
    const char *label = "Error";
    if (kind == DIAG_LEXICAL) {
        label = "Lexical Error";
        g_lex_errors++;
    } else if (kind == DIAG_SYNTAX) {
        label = "Syntax Error";
        g_syntax_errors++;
    } else {
        label = "Warning";
        g_warnings++;
    }

    if (kind != DIAG_WARNING) {
        record_reported_line(line, kind);
    }

    fprintf(stderr, "\n%s: %s\n", label, title ? title : "Unexpected error.");
    if (g_filename && g_filename[0] != '\0') {
        fprintf(stderr, "File: %s\n", g_filename);
    }
    if (line > 0 && col > 0) {
        fprintf(stderr, "Line: %d, Column: %d\n", line, col);
    } else if (line > 0) {
        fprintf(stderr, "Line: %d\n", line);
    }

    if (line > 0) {
        print_source_snippet(line, col);
    }

    if (explanation && explanation[0] != '\0') {
        fprintf(stderr, "Explanation: %s\n", explanation);
    }
    if (suggestion && suggestion[0] != '\0') {
        fprintf(stderr, "Suggestion: %s\n", suggestion);
    }
}

static char matching_open(char close_ch)
{
    switch (close_ch) {
        case ')': return '(';
        case '}': return '{';
        case ']': return '[';
        default:  return '\0';
    }
}

static char matching_close(char open_ch)
{
    switch (open_ch) {
        case '(': return ')';
        case '{': return '}';
        case '[': return ']';
        default:  return '\0';
    }
}

static const char *delim_name(char ch)
{
    switch (ch) {
        case '(': return "parenthesis '('";
        case ')': return "parenthesis ')'";
        case '{': return "brace '{'";
        case '}': return "brace '}'";
        case '[': return "bracket '['";
        case ']': return "bracket ']'";
        default:  return "delimiter";
    }
}

/* ---------- Lifecycle & source ---------- */

void diag_init(const char *filename)
{
    diag_cleanup();
    g_filename = xstrdup(filename ? filename : "<stdin>");
}

void diag_cleanup(void)
{
    free(g_filename);
    g_filename = NULL;

    for (int i = 0; i < g_line_count; i++) {
        free(g_lines[i]);
    }
    free(g_lines);
    g_lines = NULL;
    g_line_count = 0;
    g_line_cap = 0;

    StrNode *node = g_str_pool;
    while (node) {
        StrNode *next = node->next;
        free(node->str);
        free(node);
        node = next;
    }
    g_str_pool = NULL;

    free(g_pending.message);
    g_pending.message = NULL;
    g_pending.active = 0;

    g_prev_tok = (TokenInfo){0, 0, 0, NULL};
    g_curr_tok = (TokenInfo){0, 0, 0, NULL};
    g_prev_tok_id = 0;
    g_curr_tok_id = 0;

    g_delim_top = 0;
    g_lex_errors = 0;
    g_syntax_errors = 0;
    g_warnings = 0;
    g_reported_syntax_count = 0;
    g_reported_lex_count = 0;
}

int diag_load_source_from_file(const char *path, char **out_buf, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return -1;
    }
    int rc = read_stream_to_buffer(fp, out_buf, out_len);
    fclose(fp);
    if (rc == 0) {
        split_buffer_into_lines(*out_buf, *out_len);
    }
    return rc;
}

int diag_load_source_from_stdin(char **out_buf, size_t *out_len)
{
    int rc = read_stream_to_buffer(stdin, out_buf, out_len);
    if (rc == 0) {
        split_buffer_into_lines(*out_buf, *out_len);
    }
    return rc;
}

const char *diag_get_filename(void)
{
    return g_filename ? g_filename : "<stdin>";
}

const char *diag_get_line(int line)
{
    if (line < 1 || line > g_line_count) {
        return NULL;
    }
    return g_lines[line - 1];
}

int diag_get_line_count(void)
{
    return g_line_count;
}

char *diag_strdup(const char *s)
{
    char *copy = xstrdup(s ? s : "");
    StrNode *node = (StrNode *)malloc(sizeof(StrNode));
    if (!node) {
        free(copy);
        fprintf(stderr, "Fatal error: out of memory.\n");
        exit(2);
    }
    node->str = copy;
    node->next = g_str_pool;
    g_str_pool = node;
    return copy;
}

/* ---------- Token tracking ---------- */

void diag_record_token(int token, int line, int col, int end_col, const char *text)
{
    g_prev_tok = g_curr_tok;
    g_prev_tok_id = g_curr_tok_id;

    g_curr_tok.line = line;
    g_curr_tok.col = col;
    g_curr_tok.end_col = (end_col >= col) ? end_col : col;
    g_curr_tok.text = diag_strdup(text ? text : "");
    g_curr_tok_id = token;
}

TokenInfo diag_get_prev_token(void)
{
    return g_prev_tok;
}

TokenInfo diag_get_curr_token(void)
{
    return g_curr_tok;
}

/* ---------- Delimiter stack ---------- */

void diag_delim_open(char ch, int line, int col)
{
    if (g_delim_top < MAX_DELIM_STACK) {
        g_delim_stack[g_delim_top].ch = ch;
        g_delim_stack[g_delim_top].line = line;
        g_delim_stack[g_delim_top].col = col;
        g_delim_stack[g_delim_top].reported = 0;
        g_delim_top++;
    }
}

void diag_delim_close(char ch, int line, int col)
{
    char expected_open = matching_open(ch);
    if (expected_open == '\0') {
        return;
    }

    if (g_delim_top == 0) {
        char title[128];
        char expl[256];
        char sugg[256];
        snprintf(title, sizeof(title), "Unmatched closing %s.", delim_name(ch));
        snprintf(expl, sizeof(expl),
                 "Found '%c' without a corresponding opening '%c'.", ch, expected_open);
        snprintf(sugg, sizeof(sugg),
                 "Remove the extra '%c' or add the missing opening '%c' earlier.",
                 ch, expected_open);
        diag_report_syntax(line, col, title, expl, sugg);
        return;
    }

    if (g_delim_stack[g_delim_top - 1].ch == expected_open) {
        g_delim_top--;
        return;
    }

    /* Search deeper to see if expected_open exists on the stack */
    int found = -1;
    for (int i = g_delim_top - 1; i >= 0; i--) {
        if (g_delim_stack[i].ch == expected_open) {
            found = i;
            break;
        }
    }

    if (found >= 0) {
        /* Report any unclosed inner delimiters before popping to the match */
        while (g_delim_top - 1 > found) {
            DelimEntry top = g_delim_stack[--g_delim_top];
            if (top.reported) {
                continue;
            }
            char close_ch = matching_close(top.ch);
            char title[128];
            char expl[256];
            char sugg[256];
            snprintf(title, sizeof(title),
                     "Unclosed %s before '%c'.", delim_name(top.ch), ch);
            snprintf(expl, sizeof(expl),
                     "Expected closing '%c' to match '%c' opened at line %d before encountering '%c'.",
                     close_ch, top.ch, top.line, ch);
            snprintf(sugg, sizeof(sugg),
                     "Add the missing '%c' before '%c' (or fix the nesting order).",
                     close_ch, ch);
            diag_report_syntax(line, col, title, expl, sugg);
            diag_report_note_at(top.line, top.col, "Opening delimiter is here.");
        }
        g_delim_top--; /* Pop the matching opener */
    } else {
        char title[128];
        char expl[256];
        char sugg[256];
        DelimEntry top = g_delim_stack[g_delim_top - 1];
        snprintf(title, sizeof(title), "Mismatched closing %s.", delim_name(ch));
        snprintf(expl, sizeof(expl),
                 "Found '%c', which does not match the unclosed '%c' opened at line %d.",
                 ch, top.ch, top.line);
        snprintf(sugg, sizeof(sugg),
                 "Replace '%c' with '%c' or remove the extra '%c'.",
                 ch, matching_close(top.ch), ch);
        diag_report_syntax(line, col, title, expl, sugg);
        diag_report_note_at(top.line, top.col, "Most recent unclosed delimiter is here.");
    }
}

void diag_delim_check_unclosed(void)
{
    while (g_delim_top > 0) {
        DelimEntry top = g_delim_stack[--g_delim_top];
        if (top.reported) {
            continue;
        }
        char close_ch = matching_close(top.ch);
        char title[128];
        char expl[256];
        char sugg[256];
        snprintf(title, sizeof(title), "Unclosed %s.", delim_name(top.ch));
        snprintf(expl, sizeof(expl),
                 "The %s opened at line %d was never closed before the end of the file.",
                 delim_name(top.ch), top.line);
        snprintf(sugg, sizeof(sugg),
                 "Add the matching closing '%c' before the end of the block or file.",
                 close_ch);
        diag_report_syntax(top.line, top.col, title, expl, sugg);
    }
}

int diag_has_unclosed_delims(void)
{
    return g_delim_top > 0;
}

int diag_delim_peek_top(char *out_ch, int *out_line, int *out_col)
{
    if (g_delim_top <= 0) {
        return 0;
    }
    DelimEntry top = g_delim_stack[g_delim_top - 1];
    if (out_ch)   *out_ch = top.ch;
    if (out_line) *out_line = top.line;
    if (out_col)  *out_col = top.col;
    return 1;
}

/* ---------- Public reporting ---------- */

void diag_report_lexical(int line, int col,
                         const char *title,
                         const char *explanation,
                         const char *suggestion)
{
    emit_diagnostic(DIAG_LEXICAL, line, col, title, explanation, suggestion);
}

void diag_report_syntax(int line, int col,
                        const char *title,
                        const char *explanation,
                        const char *suggestion)
{
    emit_diagnostic(DIAG_SYNTAX, line, col, title, explanation, suggestion);
}

void diag_report_warning(int line, int col,
                         const char *title,
                         const char *explanation,
                         const char *suggestion)
{
    emit_diagnostic(DIAG_WARNING, line, col, title, explanation, suggestion);
}

void diag_report_note_at(int line, int col, const char *message)
{
    fprintf(stderr, "Note (Line %d, Column %d): %s\n", line, col, message);
    if (line > 0) {
        print_source_snippet(line, col);
    }
}

/* ---------- Smart translation of Bison's detailed error message ---------- */

static int str_contains(const char *haystack, const char *needle)
{
    return haystack && needle && strstr(haystack, needle) != NULL;
}

static void extract_unexpected(const char *msg, char *out, size_t out_sz)
{
    out[0] = '\0';
    const char *p = strstr(msg, "unexpected ");
    if (!p) {
        return;
    }
    p += strlen("unexpected ");
    const char *comma = strchr(p, ',');
    size_t len = comma ? (size_t)(comma - p) : strlen(p);
    if (len >= out_sz) {
        len = out_sz - 1;
    }
    memcpy(out, p, len);
    out[len] = '\0';
}

static void extract_expecting(const char *msg, char *out, size_t out_sz)
{
    out[0] = '\0';
    const char *p = strstr(msg, "expecting ");
    if (!p) {
        return;
    }
    p += strlen("expecting ");
    size_t len = strlen(p);
    if (len >= out_sz) {
        len = out_sz - 1;
    }
    memcpy(out, p, len);
    out[len] = '\0';
}

static int is_previous_stmt_terminator(const char *text)
{
    if (!text || text[0] == '\0') {
        return 1;
    }
    return strcmp(text, ";") == 0 ||
           strcmp(text, "{") == 0 ||
           strcmp(text, "}") == 0 ||
           strcmp(text, ":") == 0;
}

void diag_set_pending_yyerror(int line, int col, const char *bison_message)
{
    /* Flush any earlier pending error before replacing it */
    if (g_pending.active) {
        diag_flush_pending_yyerror();
    }
    g_pending.active = 1;
    g_pending.line = line;
    g_pending.col = col;
    free(g_pending.message);
    g_pending.message = xstrdup(bison_message ? bison_message : "syntax error");
    g_pending.prev = g_prev_tok;
    g_pending.curr = g_curr_tok;
}

void diag_cancel_pending_yyerror(void)
{
    g_pending.active = 0;
    free(g_pending.message);
    g_pending.message = NULL;
}

int diag_has_pending_yyerror(void)
{
    return g_pending.active;
}

void diag_flush_pending_yyerror(void)
{
    if (!g_pending.active) {
        return;
    }

    int line = g_pending.line;
    int col = g_pending.col;
    char *msg = g_pending.message;
    TokenInfo prev = g_pending.prev;
    TokenInfo curr = g_pending.curr;

    g_pending.active = 0;
    g_pending.message = NULL;

    /* Avoid duplicate noise if a lexical error was just reported on this token */
    if (str_contains(msg, "invalid token") || str_contains(msg, "INVALID_TOKEN")) {
        free(msg);
        return;
    }

    /* Avoid cascading missing-semicolon noise directly after an unterminated string */
    if (prev.text && strcmp(prev.text, "<unterminated-string>") == 0) {
        free(msg);
        return;
    }

    char unexp[128];
    char expec[256];
    extract_unexpected(msg, unexp, sizeof(unexp));
    extract_expecting(msg, expec, sizeof(expec));

    /* Detect unclosed '[' or '(' before ';', '{', ')', '}', ',', '=' using the delimiter stack.
     * Note: if the unexpected lookahead token is itself an opener ('{', '(', '['), the lexer
     * has already pushed it onto g_delim_stack, so inspect the entry directly beneath it. */
    int delim_idx = g_delim_top - 1;
    if (delim_idx >= 0 &&
        ((str_contains(unexp, "'{'") && g_delim_stack[delim_idx].ch == '{') ||
         (str_contains(unexp, "'('") && g_delim_stack[delim_idx].ch == '(') ||
         (str_contains(unexp, "'['") && g_delim_stack[delim_idx].ch == '['))) {
        delim_idx--;
    }
    if (delim_idx >= 0) {
        char top_delim = g_delim_stack[delim_idx].ch;
        int top_line = g_delim_stack[delim_idx].line;
        int top_col = g_delim_stack[delim_idx].col;
        if (top_delim == '[' &&
            (str_contains(unexp, "';'") || str_contains(unexp, "')'") ||
             str_contains(unexp, "'}'") || str_contains(unexp, "','") ||
             str_contains(unexp, "'='"))) {
            if (!diag_was_line_reported(line, DIAG_SYNTAX)) {
                char expl[256];
                snprintf(expl, sizeof(expl),
                         "Expected closing ']' to match '[' opened at line %d before %s.",
                         top_line, unexp);
                diag_report_syntax(line, col,
                                   "Missing closing bracket ']'.",
                                   expl,
                                   "Add the missing ']' to close the array size or index expression.");
                diag_report_note_at(top_line, top_col, "Opening bracket '[' is here.");
                g_delim_stack[delim_idx].reported = 1;
            }
            free(msg);
            return;
        }
        if (top_delim == '(' &&
            (str_contains(unexp, "'{'") || str_contains(unexp, "';'"))) {
            if (!diag_was_line_reported(line, DIAG_SYNTAX)) {
                char expl[256];
                snprintf(expl, sizeof(expl),
                         "Expected closing ')' to match '(' opened at line %d before %s.",
                         top_line, unexp);
                diag_report_syntax(line, col,
                                   "Missing closing parenthesis ')'.",
                                   expl,
                                   "Add the missing ')' before the block or statement ends.");
                diag_report_note_at(top_line, top_col, "Opening parenthesis '(' is here.");
                g_delim_stack[delim_idx].reported = 1;
            }
            free(msg);
            return;
        }
    }

    /* Case 1: Missing semicolon */
    if (str_contains(expec, "';'") &&
        prev.line > 0 &&
        !is_previous_stmt_terminator(prev.text) &&
        !str_contains(unexp, "';'")) {
        /* If error is at a new line or before '}' / 'else', point right after prev token */
        int target_line = (curr.line > prev.line || str_contains(unexp, "'}'") ||
                           str_contains(unexp, "end of file"))
                          ? prev.line : line;
        int target_col = (target_line == prev.line) ? prev.end_col + 1 : col;

        /* Skip if this exact line already got a delimiter diagnostic */
        if (!diag_was_line_reported(target_line, DIAG_SYNTAX) ||
            target_line != line) {
            char expl[320];
            char sugg[256];
            if (prev.text && prev.text[0] != '\0') {
                if (curr.line > prev.line && unexp[0] != '\0' &&
                    !str_contains(unexp, "end of file")) {
                    snprintf(expl, sizeof(expl),
                             "Expected ';' after '%s', but found %s on line %d.",
                             prev.text, unexp, curr.line);
                } else {
                    snprintf(expl, sizeof(expl),
                             "Expected ';' after '%s' before %s.",
                             prev.text, unexp[0] ? unexp : "the next token");
                }
            } else {
                snprintf(expl, sizeof(expl),
                         "A statement or declaration is missing a terminating semicolon.");
            }
            snprintf(sugg, sizeof(sugg),
                     "Add ';' at the end of line %d.", target_line);
            diag_report_syntax(target_line, target_col,
                               "Missing semicolon.", expl, sugg);
        }
        free(msg);
        return;
    }

    /* Case 2: Unexpected end of file */
    if (str_contains(unexp, "end of file")) {
        if (diag_has_unclosed_delims()) {
            /* Delimiter check at end of parse will give exact opening-line diagnostics */
            free(msg);
            return;
        }
        char expl[256];
        snprintf(expl, sizeof(expl),
                 "Reached the end of the file unexpectedly while expecting %s.",
                 expec[0] ? expec : "more tokens");
        diag_report_syntax(prev.line > 0 ? prev.line : line,
                           prev.line > 0 ? prev.end_col + 1 : col,
                           "Unexpected end of file.",
                           expl,
                           "Complete the unfinished statement, declaration, or block.");
        free(msg);
        return;
    }

    /* Case 3: Missing '(' in control statements */
    if (str_contains(expec, "'('") && prev.text &&
        (strcmp(prev.text, "if") == 0 || strcmp(prev.text, "while") == 0 ||
         strcmp(prev.text, "for") == 0 || strcmp(prev.text, "switch") == 0)) {
        char title[128];
        char expl[256];
        char sugg[256];
        snprintf(title, sizeof(title),
                 "Missing '(' after '%s'.", prev.text);
        snprintf(expl, sizeof(expl),
                 "The condition or header of a '%s' statement must be enclosed in parentheses.",
                 prev.text);
        snprintf(sugg, sizeof(sugg),
                 "Add '(' immediately after '%s' and a matching ')' after its condition.",
                 prev.text);
        diag_report_syntax(line, col, title, expl, sugg);
        free(msg);
        return;
    }

    /* Case 4: Missing closing ')' */
    if (str_contains(expec, "')'") && !str_contains(unexp, "')'")) {
        /* If delimiter stack already flagged this line, skip duplicate */
        if (!diag_was_line_reported(line, DIAG_SYNTAX)) {
            char expl[256];
            snprintf(expl, sizeof(expl),
                     "Expected closing ')' before %s.",
                     unexp[0] ? unexp : "the next token");
            diag_report_syntax(line, col,
                               "Missing closing parenthesis ')'.",
                               expl,
                               "Add the missing ')' to close the parenthesized expression or parameter list.");
        }
        free(msg);
        return;
    }

    /* Case 5: Missing closing ']' */
    if (str_contains(expec, "']'") && !str_contains(unexp, "']'")) {
        if (!diag_was_line_reported(line, DIAG_SYNTAX)) {
            char expl[256];
            snprintf(expl, sizeof(expl),
                     "Expected closing ']' before %s.",
                     unexp[0] ? unexp : "the next token");
            diag_report_syntax(line, col,
                               "Missing closing bracket ']'.",
                               expl,
                               "Add the missing ']' to close the array size or index expression.");
        }
        free(msg);
        return;
    }

    /* Case 6: Missing '{' for function body or switch */
    if (str_contains(expec, "'{'")) {
        char expl[256];
        snprintf(expl, sizeof(expl),
                 "Expected opening '{' before %s.",
                 unexp[0] ? unexp : "the next token");
        diag_report_syntax(line, col,
                           "Missing opening brace '{'.",
                           expl,
                           "Add '{' to start the block or function body.");
        free(msg);
        return;
    }

    /* Case 7: Extra/unexpected closing delimiter (already explained by delimiter stack) */
    if ((str_contains(unexp, "'}'") || str_contains(unexp, "')'") || str_contains(unexp, "']'")) &&
        diag_was_line_reported(line, DIAG_SYNTAX)) {
        free(msg);
        return;
    }

    /* Case 8: Stray 'else' without matching 'if' */
    if (str_contains(unexp, "'else'")) {
        diag_report_syntax(line, col,
                           "Unexpected 'else' without matching 'if'.",
                           "An 'else' clause must immediately follow an 'if' statement.",
                           "Check for a stray semicolon after 'if (...)', missing braces, or a missing 'if' statement.");
        free(msg);
        return;
    }

    /* Case 9: Empty expression / missing operand before ';', ')', ']' */
    if (str_contains(unexp, "';'") || str_contains(unexp, "')'") || str_contains(unexp, "']'")) {
        if (prev.text &&
            (strcmp(prev.text, "=") == 0 || strcmp(prev.text, "+") == 0 ||
             strcmp(prev.text, "-") == 0 || strcmp(prev.text, "*") == 0 ||
             strcmp(prev.text, "/") == 0 || strcmp(prev.text, "%") == 0 ||
             strcmp(prev.text, "==") == 0 || strcmp(prev.text, "!=") == 0 ||
             strcmp(prev.text, "<") == 0 || strcmp(prev.text, ">") == 0 ||
             strcmp(prev.text, "<=") == 0 || strcmp(prev.text, ">=") == 0 ||
             strcmp(prev.text, "&&") == 0 || strcmp(prev.text, "||") == 0 ||
             strcmp(prev.text, "(") == 0)) {
            char expl[256];
            snprintf(expl, sizeof(expl),
                     "Found %s right after '%s' where an expression or operand was expected.",
                     unexp, prev.text);
            diag_report_syntax(line, col,
                               "Missing expression or operand.",
                               expl,
                               "Provide a value, variable, or sub-expression after the operator.");
            free(msg);
            return;
        }
    }

    /* Fallback: formatted Bison message with actionable suggestion */
    char title[160];
    char expl[320];
    char sugg[256];
    if (unexp[0] != '\0') {
        snprintf(title, sizeof(title), "Unexpected %s.", unexp);
    } else {
        snprintf(title, sizeof(title), "Syntax error.");
    }
    if (expec[0] != '\0') {
        snprintf(expl, sizeof(expl), "Unexpected %s; expected %s.",
                 unexp[0] ? unexp : "token", expec);
        snprintf(sugg, sizeof(sugg),
                 "Check the syntax near %s and verify that it matches the expected construct (%s).",
                 unexp[0] ? unexp : "this line", expec);
    } else {
        snprintf(expl, sizeof(expl), "%s", msg);
        snprintf(sugg, sizeof(sugg),
                 "Review the statement near line %d for typos, missing operators, or misplaced punctuation.",
                 line);
    }
    diag_report_syntax(line, col, title, expl, sugg);
    free(msg);
}

int diag_was_line_reported(int line, DiagKind kind)
{
    if (kind == DIAG_SYNTAX) {
        for (int i = 0; i < g_reported_syntax_count; i++) {
            if (g_reported_syntax_lines[i] == line) {
                return 1;
            }
        }
    } else if (kind == DIAG_LEXICAL) {
        for (int i = 0; i < g_reported_lex_count; i++) {
            if (g_reported_lex_lines[i] == line) {
                return 1;
            }
        }
    }
    return 0;
}

/* ---------- Counters & summary ---------- */

int diag_lexical_error_count(void) { return g_lex_errors; }
int diag_syntax_error_count(void)  { return g_syntax_errors; }
int diag_warning_count(void)       { return g_warnings; }
int diag_total_error_count(void)   { return g_lex_errors + g_syntax_errors; }

void diag_print_summary(void)
{
    int total = diag_total_error_count();
    if (total == 0) {
        printf("\n----------------------------------------\n");
        printf("Analysis completed: No lexical or syntax errors found.\n");
        if (g_warnings > 0) {
            printf("Warnings: %d\n", g_warnings);
        }
    } else {
        fprintf(stderr, "\n----------------------------------------\n");
        fprintf(stderr,
                "Analysis failed: %d error(s) found (%d lexical, %d syntax, %d warning(s)).\n",
                total, g_lex_errors, g_syntax_errors, g_warnings);
    }
}
