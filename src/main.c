#include "diagnostics.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int yyparse(void);
void lexer_set_input_buffer(const char *data, size_t len);
void lexer_cleanup(void);

static void print_usage(const char *prog)
{
    fprintf(stderr, "Usage: %s [source_file]\n", prog);
    fprintf(stderr, "       %s < source_file\n", prog);
    fprintf(stderr, "\nOptions:\n");
    fprintf(stderr, "  -h, --help    Show this help message and exit.\n");
}

int main(int argc, char *argv[])
{
    const char *filename = "<stdin>";
    int read_from_file = 0;

    if (argc > 2) {
        fprintf(stderr, "Error: Too many arguments.\n");
        print_usage(argv[0]);
        return 2;
    }

    if (argc == 2) {
        if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        filename = argv[1];
        read_from_file = 1;
    }

    diag_init(filename);

    char *buf = NULL;
    size_t len = 0;
    int load_rc;

    if (read_from_file) {
        load_rc = diag_load_source_from_file(filename, &buf, &len);
        if (load_rc != 0) {
            fprintf(stderr, "Error: Could not open or read file '%s'.\n", filename);
            diag_cleanup();
            return 2;
        }
    } else {
        load_rc = diag_load_source_from_stdin(&buf, &len);
        if (load_rc != 0) {
            fprintf(stderr, "Error: Could not read from standard input.\n");
            diag_cleanup();
            return 2;
        }
    }

    printf("Compiler Error Detector\n");
    printf("Analyzing: %s\n", filename);
    printf("----------------------------------------\n");
    fflush(stdout);

    lexer_set_input_buffer(buf, len);
    int parse_rc = yyparse();

    /* Flush any deferred syntax error not superseded by a custom recovery rule */
    diag_flush_pending_yyerror();

    /* Report any unclosed opening delimiters with exact opening line numbers */
    diag_delim_check_unclosed();

    /* Ensure parse failure is counted even if no diagnostic fired unexpectedly */
    if (parse_rc != 0 && diag_total_error_count() == 0) {
        diag_report_syntax(diag_get_curr_token().line,
                           diag_get_curr_token().col,
                           "Syntax error.",
                           "Parsing failed unexpectedly.",
                           "Review the input for malformed syntax or missing delimiters.");
    }

    diag_print_summary();

    int exit_code = (diag_total_error_count() > 0) ? 1 : 0;

    lexer_cleanup();
    free(buf);
    diag_cleanup();

    return exit_code;
}
