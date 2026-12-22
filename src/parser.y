%{
#include "diagnostics.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int yylex(void);
void yyerror(const char *message);
extern int yylineno;

static void report_missing_semi_after_prev(const char *construct_name,
                                           const char *suggestion)
{
    TokenInfo prev = diag_get_prev_token();
    TokenInfo curr = diag_get_curr_token();
    int line = (prev.line > 0) ? prev.line : curr.line;
    int col = (prev.line > 0) ? prev.end_col + 1 : curr.col;

    char expl[320];
    if (prev.text && prev.text[0] != '\0' && curr.text && curr.text[0] != '\0') {
        snprintf(expl, sizeof(expl),
                 "%s must end with ';'. Found '%s' on line %d after '%s'.",
                 construct_name, curr.text, curr.line, prev.text);
    } else {
        snprintf(expl, sizeof(expl),
                 "%s must end with a semicolon (';').", construct_name);
    }

    diag_cancel_pending_yyerror();
    if (prev.text && strcmp(prev.text, "<unterminated-string>") == 0) {
        return;
    }
    diag_report_syntax(line, col, "Missing semicolon.", expl, suggestion);
}
%}

%locations
%define parse.error detailed

%union {
    char *str;
}

/* Keywords */
%token <str> INT "'int'" FLOAT "'float'" DOUBLE "'double'" CHAR "'char'" VOID "'void'" CONST "'const'"
%token <str> IF "'if'" ELSE "'else'" WHILE "'while'" DO "'do'" FOR "'for'" SWITCH "'switch'"
%token <str> CASE "'case'" DEFAULT "'default'" BREAK "'break'" CONTINUE "'continue'" RETURN "'return'" SIZEOF "'sizeof'"

/* Literals & identifiers */
%token <str> IDENTIFIER "identifier" NUMBER "number" FLOAT_LITERAL "floating-point literal"
%token <str> CHAR_LITERAL "character literal" STRING_LITERAL "string literal"
%token <str> INVALID_TOKEN "invalid token"

/* Multi-character operators */
%token <str> EQ "'=='" NE "'!='" LE "'<='" GE "'>='" AND "'&&'" OR "'||'" INC "'++'" DEC "'--'"
%token <str> ADD_ASSIGN "'+='" SUB_ASSIGN "'-='" MUL_ASSIGN "'*='" DIV_ASSIGN "'/='" MOD_ASSIGN "'%='"

/* Precedence (lowest to highest) */
%precedence LOWER_THAN_ELSE
%precedence ELSE

%right '=' ADD_ASSIGN SUB_ASSIGN MUL_ASSIGN DIV_ASSIGN MOD_ASSIGN
%right '?' ':'
%left OR
%left AND
%left EQ NE
%left '<' '>' LE GE
%left '+' '-'
%left '*' '/' '%'
%precedence '!' UNARY_PLUS UNARY_MINUS PREFIX_INC PREFIX_DEC
%precedence INC DEC '['

%start program

%%

program:
    %empty
    {
        diag_report_warning(1, 1,
                            "Empty input.",
                            "No declarations or functions were found in the input.",
                            "Provide a C-like program (for example, int main() { return 0; }).");
    }
    | external_list
    ;

external_list:
    external_decl
    | external_list external_decl
    ;

external_decl:
    function_definition
    | function_prototype
    | declaration
    | INVALID_TOKEN
    | error ';'
    {
        diag_flush_pending_yyerror();
        yyerrok;
    }
    | error '}'
    {
        diag_flush_pending_yyerror();
        yyerrok;
    }
    ;

type_specifier:
    INT
    | FLOAT
    | DOUBLE
    | CHAR
    | VOID
    ;

type:
    type_specifier
    | CONST type_specifier
    ;

/* ---------- Functions ---------- */

function_definition:
    type IDENTIFIER '(' param_list_opt ')' compound_statement
    ;

function_prototype:
    type IDENTIFIER '(' param_list_opt ')' ';'
    ;

param_list_opt:
    %empty
    | VOID
    | param_list
    ;

param_list:
    param_decl
    | param_list ',' param_decl
    ;

param_decl:
    type IDENTIFIER
    | type IDENTIFIER param_array_dims
    ;

param_array_dims:
    '[' ']'
    | '[' expression ']'
    | param_array_dims '[' expression ']'
    ;

/* ---------- Variable & Array Declarations ---------- */

declaration:
    type init_declarator_list ';'
    | type init_declarator_list error
    {
        report_missing_semi_after_prev("Variable declarations",
                                       "Add ';' after the variable declaration.");
        yyerrok;
    }
    | type ';'
    {
        diag_report_warning(@1.first_line, @1.first_column,
                            "Empty declaration.",
                            "A type specifier was written without declaring any variable name.",
                            "Add a variable name before ';', or remove the unused type specifier.");
    }
    ;

init_declarator_list:
    init_declarator
    | init_declarator_list ',' init_declarator
    ;

init_declarator:
    IDENTIFIER
    | IDENTIFIER '=' initializer
    | IDENTIFIER array_dims
    | IDENTIFIER array_dims '=' initializer
    ;

array_dims:
    '[' ']'
    | '[' expression ']'
    | array_dims '[' expression ']'
    ;

initializer:
    expression
    | '{' '}'
    | '{' initializer_list '}'
    | '{' initializer_list ',' '}'
    ;

initializer_list:
    initializer
    | initializer_list ',' initializer
    ;

/* ---------- Blocks & Statements ---------- */

compound_statement:
    '{' '}'
    | '{' block_item_list '}'
    ;

block_item_list:
    block_item
    | block_item_list block_item
    ;

block_item:
    declaration
    | statement
    | error ';'
    {
        diag_flush_pending_yyerror();
        yyerrok;
    }
    ;

statement:
    expression_statement
    | return_statement
    | break_statement
    | continue_statement
    | if_statement
    | ELSE statement
    {
        diag_report_syntax(@1.first_line, @1.first_column,
                           "Unexpected 'else' without matching 'if'.",
                           "An 'else' clause must immediately follow an 'if' statement.",
                           "Check for a stray semicolon after 'if (...)', missing braces, or a missing 'if' statement.");
    }
    | while_statement
    | do_while_statement
    | for_statement
    | switch_statement
    | compound_statement
    ;

expression_statement:
    ';'
    | expression ';'
    ;

return_statement:
    RETURN ';'
    | RETURN expression ';'
    | RETURN error
    {
        report_missing_semi_after_prev("Return statements",
                                       "Add ';' after the return statement.");
        yyerrok;
    }
    ;

break_statement:
    BREAK ';'
    ;

continue_statement:
    CONTINUE ';'
    ;

if_statement:
    IF '(' expression ')' statement %prec LOWER_THAN_ELSE
    | IF '(' expression ')' statement ELSE statement
    ;

while_statement:
    WHILE '(' expression ')' statement
    ;

do_while_statement:
    DO statement WHILE '(' expression ')' ';'
    ;

for_statement:
    FOR '(' for_init ';' expr_opt ';' expr_opt ')' statement
    ;

for_init:
    %empty
    | expression
    | type init_declarator_list
    ;

expr_opt:
    %empty
    | expression
    ;

switch_statement:
    SWITCH '(' expression ')' '{' switch_body_opt '}'
    ;

switch_body_opt:
    %empty
    | switch_section_list
    ;

switch_section_list:
    switch_section
    | switch_section_list switch_section
    ;

switch_section:
    CASE expression ':'
    | DEFAULT ':'
    | block_item
    ;

/* ---------- Expressions ---------- */

arg_list_opt:
    %empty
    | arg_list
    ;

arg_list:
    expression
    | arg_list ',' expression
    ;

expression:
    primary
    | expression '[' expression ']'
    | IDENTIFIER '(' arg_list_opt ')'
    | expression INC
    | expression DEC
    | INC expression %prec PREFIX_INC
    | DEC expression %prec PREFIX_DEC
    | '+' expression %prec UNARY_PLUS
    | '-' expression %prec UNARY_MINUS
    | '!' expression
    | SIZEOF '(' type ')'
    | SIZEOF '(' expression ')'
    | expression '*' expression
    | expression '/' expression
    | expression '%' expression
    | expression '+' expression
    | expression '-' expression
    | expression '<' expression
    | expression '>' expression
    | expression LE expression
    | expression GE expression
    | expression EQ expression
    | expression NE expression
    | expression AND expression
    | expression OR expression
    | expression '?' expression ':' expression
    | expression '=' expression
    | expression ADD_ASSIGN expression
    | expression SUB_ASSIGN expression
    | expression MUL_ASSIGN expression
    | expression DIV_ASSIGN expression
    | expression MOD_ASSIGN expression
    ;

primary:
    NUMBER
    | FLOAT_LITERAL
    | CHAR_LITERAL
    | string_literal
    | IDENTIFIER
    | '(' expression ')'
    | INVALID_TOKEN
    ;

string_literal:
    STRING_LITERAL
    | string_literal STRING_LITERAL
    ;

%%

void yyerror(const char *message)
{
    diag_set_pending_yyerror(yylloc.first_line, yylloc.first_column, message);
}
