%{
#include "parser.tab.h"
#include "diagnostics.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int lex_col = 1;
static int comment_start_line = 0;
static int comment_start_col = 0;
static int str_start_line = 0;
static int str_start_col = 0;
static YY_BUFFER_STATE active_buf = NULL;

#define YY_USER_ACTION                                      \
    do {                                                    \
        yylloc.first_line = yylineno;                       \
        yylloc.first_column = lex_col;                      \
        yylloc.last_line = yylineno;                        \
        yylloc.last_column = lex_col + (int)yyleng - 1;     \
        lex_col += (int)yyleng;                             \
    } while (0);

#define EMIT_TOK(tok)                                       \
    do {                                                    \
        yylval.str = diag_strdup(yytext);                   \
        diag_record_token((tok),                            \
                          yylloc.first_line,                \
                          yylloc.first_column,              \
                          yylloc.last_column,               \
                          yytext);                          \
        return (tok);                                       \
    } while (0)

#define EMIT_CHAR(c)                                        \
    do {                                                    \
        yylval.str = diag_strdup(yytext);                   \
        diag_record_token((int)(unsigned char)(c),          \
                          yylloc.first_line,                \
                          yylloc.first_column,              \
                          yylloc.last_column,               \
                          yytext);                          \
        return (int)(unsigned char)(c);                     \
    } while (0)

void lexer_set_input_buffer(const char *data, size_t len)
{
    if (active_buf) {
        yy_delete_buffer(active_buf);
        active_buf = NULL;
    }
    yylineno = 1;
    lex_col = 1;
    comment_start_line = 0;
    comment_start_col = 0;
    str_start_line = 0;
    str_start_col = 0;
    active_buf = yy_scan_bytes(data, (int)len);
}

void lexer_cleanup(void)
{
    if (active_buf) {
        yy_delete_buffer(active_buf);
        active_buf = NULL;
    }
}
%}

%option noyywrap nounput noinput yylineno

%x COMMENT
%x STRING
%x CHARLIT

DIGIT       [0-9]
HEXDIGIT    [0-9a-fA-F]
LETTER      [a-zA-Z_]
IDENTIFIER  {LETTER}({LETTER}|{DIGIT})*
EXP         [eE][+-]?{DIGIT}+
INT_SUFFIX  [uUlL]+
FLT_SUFFIX  [fFlL]

%%

    /* Preprocessor directives (accepted standard directives are skipped cleanly) */
^[ \t]*#[ \t]*(include|define|ifdef|ifndef|if|else|elif|endif|undef|pragma|line)([ \t][^\n]*)? {
                /* Skip standard C preprocessor directive */
            }
^[ \t]*#[ \t]*{IDENTIFIER}[^\n]* {
                char title[128];
                char expl[256];
                snprintf(title, sizeof(title),
                         "Unknown preprocessor directive '%s'.", yytext);
                snprintf(expl, sizeof(expl),
                         "The directive '%s' is not a recognized C preprocessor directive.",
                         yytext);
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    title, expl,
                                    "Check the spelling (e.g., #include, #define, #ifdef).");
            }

    /* Multi-line comments */
"/*"        {
                comment_start_line = yylloc.first_line;
                comment_start_col = yylloc.first_column;
                BEGIN(COMMENT);
            }
<COMMENT>"*/" {
                BEGIN(INITIAL);
            }
<COMMENT>\n {
                lex_col = 1;
            }
<COMMENT>.  { /* Consume comment character */ }
<COMMENT><<EOF>> {
                diag_report_lexical(comment_start_line, comment_start_col,
                                    "Unterminated multi-line comment.",
                                    "A '/*' comment started here was never closed with '*/' before end of file.",
                                    "Add '*/' to close the comment.");
                BEGIN(INITIAL);
                yyterminate();
            }

    /* Single-line comments */
"//".*      { /* Ignore single-line comment */ }

    /* Unmatched closing comment token outside comment */
"*/"        {
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    "Unexpected comment terminator '*/'.",
                                    "Found '*/' without a matching opening '/*'.",
                                    "Remove the stray '*/' or add '/*' before the comment text.");
                EMIT_TOK(INVALID_TOKEN);
            }

    /* String literals with escape handling and unterminated detection */
\"          {
                str_start_line = yylloc.first_line;
                str_start_col = yylloc.first_column;
                BEGIN(STRING);
            }
<STRING>\\[^\n] { /* Escape sequence inside string */ }
<STRING>\"  {
                BEGIN(INITIAL);
                yylval.str = diag_strdup("<string>");
                diag_record_token(STRING_LITERAL, str_start_line, str_start_col,
                                  yylloc.last_column, "\"...\"");
                yylloc.first_line = str_start_line;
                yylloc.first_column = str_start_col;
                return STRING_LITERAL;
            }
<STRING>\n  {
                diag_report_lexical(str_start_line, str_start_col,
                                    "Unterminated string literal.",
                                    "A double-quoted string literal reached the end of the line without a closing '\"'.",
                                    "Add a closing '\"' at the end of the string.");
                lex_col = 1;
                BEGIN(INITIAL);
                yylval.str = diag_strdup("<unterminated-string>");
                diag_record_token(STRING_LITERAL, str_start_line, str_start_col,
                                  str_start_col, "<unterminated-string>");
                yylloc.first_line = str_start_line;
                yylloc.first_column = str_start_col;
                return STRING_LITERAL;
            }
<STRING>.   { /* Consume string character */ }
<STRING><<EOF>> {
                diag_report_lexical(str_start_line, str_start_col,
                                    "Unterminated string literal.",
                                    "A double-quoted string literal reached end of file without a closing '\"'.",
                                    "Add a closing '\"' to terminate the string.");
                BEGIN(INITIAL);
                yyterminate();
            }

    /* Character literals */
''          {
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    "Empty character literal.",
                                    "A character literal '' must contain exactly one character or escape sequence.",
                                    "Place a character inside single quotes (e.g., 'a' or '\\0').");
                EMIT_TOK(CHAR_LITERAL);
            }
'([^'\\\n]|\\[abfnrtv\\'"0]|\\x{HEXDIGIT}{1,2}|\\[0-7]{1,3})' {
                EMIT_TOK(CHAR_LITERAL);
            }
'([^'\\\n]|\\.)+' {
                char expl[256];
                snprintf(expl, sizeof(expl),
                         "Character literal %s contains more than one character.", yytext);
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    "Multi-character literal.",
                                    expl,
                                    "Use double quotes for strings (\"...\") or a single character inside single quotes.");
                EMIT_TOK(CHAR_LITERAL);
            }
'([^'\\\n]|\\.)*(\n|$) {
                int err_line = yylloc.first_line;
                int err_col = yylloc.first_column;
                diag_report_lexical(err_line, err_col,
                                    "Unterminated character literal.",
                                    "A single-quoted character literal is missing its closing apostrophe '''.",
                                    "Add a closing single quote (e.g., 'a').");
                if (yyleng > 0 && yytext[yyleng - 1] == '\n') {
                    lex_col = 1;
                }
                yylval.str = diag_strdup("<unterminated-char>");
                diag_record_token(CHAR_LITERAL, err_line, err_col, err_col, yytext);
                return CHAR_LITERAL;
            }

    /* Keywords */
"int"       { EMIT_TOK(INT); }
"float"     { EMIT_TOK(FLOAT); }
"double"    { EMIT_TOK(DOUBLE); }
"char"      { EMIT_TOK(CHAR); }
"void"      { EMIT_TOK(VOID); }
"const"     { EMIT_TOK(CONST); }
"if"        { EMIT_TOK(IF); }
"else"      { EMIT_TOK(ELSE); }
"while"     { EMIT_TOK(WHILE); }
"do"        { EMIT_TOK(DO); }
"for"       { EMIT_TOK(FOR); }
"switch"    { EMIT_TOK(SWITCH); }
"case"      { EMIT_TOK(CASE); }
"default"   { EMIT_TOK(DEFAULT); }
"break"     { EMIT_TOK(BREAK); }
"continue"  { EMIT_TOK(CONTINUE); }
"return"    { EMIT_TOK(RETURN); }
"sizeof"    { EMIT_TOK(SIZEOF); }

    /* Malformed numeric literals (must precede valid numeric rules where needed) */
{DIGIT}+"."{DIGIT}*"."({DIGIT}|".")* {
                char title[128];
                char expl[256];
                snprintf(title, sizeof(title),
                         "Invalid floating-point literal '%s'.", yytext);
                snprintf(expl, sizeof(expl),
                         "The number '%s' contains more than one decimal point.", yytext);
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    title, expl,
                                    "Remove the extra decimal point (e.g., 12.34).");
                EMIT_TOK(FLOAT_LITERAL);
            }
0[xX]{HEXDIGIT}*[g-zG-Z_][0-9a-zA-Z_]* {
                char title[128];
                char expl[256];
                snprintf(title, sizeof(title),
                         "Invalid hexadecimal literal '%s'.", yytext);
                snprintf(expl, sizeof(expl),
                         "Hexadecimal numbers may only contain digits 0-9 and letters a-f/A-F.");
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    title, expl,
                                    "Fix the invalid digit in the hexadecimal literal.");
                EMIT_TOK(NUMBER);
            }
0[xX]       {
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    "Incomplete hexadecimal literal.",
                                    "Found '0x' prefix without any hexadecimal digits.",
                                    "Add hexadecimal digits after '0x' (e.g., 0x1A).");
                EMIT_TOK(NUMBER);
            }

    /* Valid numeric literals */
0[xX]{HEXDIGIT}+{INT_SUFFIX}? {
                EMIT_TOK(NUMBER);
            }
{DIGIT}+"."{DIGIT}+{EXP}?{FLT_SUFFIX}? {
                EMIT_TOK(FLOAT_LITERAL);
            }
{DIGIT}+"."{EXP}?{FLT_SUFFIX}? {
                EMIT_TOK(FLOAT_LITERAL);
            }
"."{DIGIT}+{EXP}?{FLT_SUFFIX}? {
                EMIT_TOK(FLOAT_LITERAL);
            }
{DIGIT}+{EXP}{FLT_SUFFIX}? {
                EMIT_TOK(FLOAT_LITERAL);
            }
{DIGIT}+[a-zA-Z_][a-zA-Z0-9_]* {
                /* Catch invalid identifiers starting with digits (e.g., 9var, 12abc) */
                /* Note: valid suffixes like 10u, 10L, 10ul, 10LL are handled below? Let's allow them! */
                int is_valid_suffix = 1;
                const char *p = yytext;
                while (isdigit((unsigned char)*p)) p++;
                for (const char *q = p; *q; q++) {
                    if (*q != 'u' && *q != 'U' && *q != 'l' && *q != 'L') {
                        is_valid_suffix = 0;
                        break;
                    }
                }
                if (is_valid_suffix && strlen(p) <= 3) {
                    EMIT_TOK(NUMBER);
                } else {
                    char title[128];
                    char expl[256];
                    char sugg[256];
                    snprintf(title, sizeof(title),
                             "Invalid token '%s'.", yytext);
                    snprintf(expl, sizeof(expl),
                             "An identifier cannot start with a digit, and '%s' is not a valid numeric literal.",
                             yytext);
                    snprintf(sugg, sizeof(sugg),
                             "Rename the identifier so it starts with a letter or '_', or insert an operator between the number and name.");
                    diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                        title, expl, sugg);
                    EMIT_TOK(IDENTIFIER);
                }
            }
{DIGIT}+    {
                EMIT_TOK(NUMBER);
            }

    /* Identifiers */
{IDENTIFIER} { EMIT_TOK(IDENTIFIER); }

    /* Multi-character operators */
"=="        { EMIT_TOK(EQ); }
"!="        { EMIT_TOK(NE); }
"<="        { EMIT_TOK(LE); }
">="        { EMIT_TOK(GE); }
"&&"        { EMIT_TOK(AND); }
"||"        { EMIT_TOK(OR); }
"++"        { EMIT_TOK(INC); }
"--"        { EMIT_TOK(DEC); }
"+="        { EMIT_TOK(ADD_ASSIGN); }
"-="        { EMIT_TOK(SUB_ASSIGN); }
"*="        { EMIT_TOK(MUL_ASSIGN); }
"/="        { EMIT_TOK(DIV_ASSIGN); }
"%="        { EMIT_TOK(MOD_ASSIGN); }

    /* Delimiters with nesting tracking */
"("         { diag_delim_open('(', yylloc.first_line, yylloc.first_column); EMIT_CHAR('('); }
")"         { diag_delim_close(')', yylloc.first_line, yylloc.first_column); EMIT_CHAR(')'); }
"{"         { diag_delim_open('{', yylloc.first_line, yylloc.first_column); EMIT_CHAR('{'); }
"}"         { diag_delim_close('}', yylloc.first_line, yylloc.first_column); EMIT_CHAR('}'); }
"["         { diag_delim_open('[', yylloc.first_line, yylloc.first_column); EMIT_CHAR('['); }
"]"         { diag_delim_close(']', yylloc.first_line, yylloc.first_column); EMIT_CHAR(']'); }

    /* Single-character operators and punctuation */
[+\-*/%=<>!&|?:,;.] { EMIT_CHAR(yytext[0]); }

    /* Whitespace */
[ \t\r]+    { /* Ignore horizontal whitespace */ }
\n          { lex_col = 1; }

    /* Catch-all invalid character */
.           {
                char title[128];
                char expl[256];
                unsigned char ch = (unsigned char)yytext[0];
                if (isprint(ch)) {
                    snprintf(title, sizeof(title),
                             "Invalid character '%c'.", ch);
                    snprintf(expl, sizeof(expl),
                             "The character '%c' (ASCII %u) is not valid in this C-like language outside strings or comments.",
                             ch, (unsigned int)ch);
                } else {
                    snprintf(title, sizeof(title),
                             "Invalid non-printable character (0x%02X).", (unsigned int)ch);
                    snprintf(expl, sizeof(expl),
                             "Encountered an unrecognized control or binary byte (0x%02X).",
                             (unsigned int)ch);
                }
                diag_report_lexical(yylloc.first_line, yylloc.first_column,
                                    title, expl,
                                    "Remove or replace the invalid character, or enclose it inside quotes if it is meant as text.");
                EMIT_TOK(INVALID_TOKEN);
            }

%%
