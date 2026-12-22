#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <stddef.h>

typedef enum {
    DIAG_LEXICAL = 0,
    DIAG_SYNTAX,
    DIAG_WARNING
} DiagKind;

typedef struct {
    int line;
    int col;
    int end_col;
    char *text;
} TokenInfo;

/* Lifecycle & source management */
void diag_init(const char *filename);
void diag_cleanup(void);
int  diag_load_source_from_file(const char *path, char **out_buf, size_t *out_len);
int  diag_load_source_from_stdin(char **out_buf, size_t *out_len);
const char *diag_get_filename(void);
const char *diag_get_line(int line);
int  diag_get_line_count(void);

/* String arena (freed automatically by diag_cleanup) */
char *diag_strdup(const char *s);

/* Token history for accurate error location (e.g. missing semicolons) */
void diag_record_token(int token, int line, int col, int end_col, const char *text);
TokenInfo diag_get_prev_token(void);
TokenInfo diag_get_curr_token(void);

/* Delimiter tracking for unmatched/unclosed (), {}, [] */
void diag_delim_open(char ch, int line, int col);
void diag_delim_close(char ch, int line, int col);
void diag_delim_check_unclosed(void);
int  diag_has_unclosed_delims(void);
int  diag_delim_peek_top(char *out_ch, int *out_line, int *out_col);

/* Reporting API */
void diag_report_lexical(int line, int col,
                         const char *title,
                         const char *explanation,
                         const char *suggestion);

void diag_report_syntax(int line, int col,
                        const char *title,
                        const char *explanation,
                        const char *suggestion);

void diag_report_warning(int line, int col,
                         const char *title,
                         const char *explanation,
                         const char *suggestion);

/* Optional note attached immediately after a diagnostic */
void diag_report_note_at(int line, int col, const char *message);

/* Pending Bison yyerror management (prevents duplicate diagnostics) */
void diag_set_pending_yyerror(int line, int col, const char *bison_message);
void diag_cancel_pending_yyerror(void);
void diag_flush_pending_yyerror(void);
int  diag_has_pending_yyerror(void);

/* Suppress duplicate syntax errors on the exact same line when recovering */
int  diag_was_line_reported(int line, DiagKind kind);

/* Counters & summary */
int  diag_lexical_error_count(void);
int  diag_syntax_error_count(void);
int  diag_warning_count(void);
int  diag_total_error_count(void);
void diag_print_summary(void);

#endif /* DIAGNOSTICS_H */
