# Architecture & Design

## Overview

The **Compiler Error Detector** uses a modular four-file C/Flex/Bison pipeline that keeps all generated artifacts inside `build/`:

```text
Source File / stdin
        │
        ▼
  [src/main.c]
  Loads entire input into memory
  (supports both file path and stdin)
        │
        ├──► Source lines table ──► Snippet + '^' caret rendering
        ▼
  [src/lexer.l] (Flex)
  • Line/column tracking (yylloc)
  • Start conditions: COMMENT, STRING
  • Lexical error detection & recovery
  • Token history & delimiter stack updates
        │
        ▼  (tokens + YYLTYPE + yylval.str)
  [src/parser.y] (Bison, LALR(1), 0 conflicts)
  • C-like grammar (functions, control flow, arrays, expressions)
  • Human-readable token aliases
  • Targeted error rules + panic-mode sync (';', '}')
        │
        ▼
  [src/diagnostics.c]
  • Deferred yyerror slot (prevents duplicate diagnostics)
  • Smart translation of Bison detailed messages
  • Delimiter stack checks (unmatched/unclosed (), {}, [])
  • Error/warning summary & exit code (0 = pass, 1 = errors, 2 = I/O)
```

---

## Component Responsibilities

### 1. Entry Point (`src/main.c`)
- Parses CLI arguments (`[source_file]` or `stdin`, plus `-h`/`--help`).
- Buffers the full input via `diag_load_source_from_file()` or `diag_load_source_from_stdin()`, so source snippets and caret pointers work identically for both files and `stdin`.
- Feeds the buffer to Flex via `lexer_set_input_buffer()` (`yy_scan_bytes`).
- After `yyparse()`, flushes any remaining deferred error, checks for unclosed delimiters at EOF, prints the summary, frees all memory cleanly, and exits with `0` (clean) or `1` (errors found).

### 2. Diagnostic & Delimiter Engine (`src/diagnostics.h`, `src/diagnostics.c`)
- **Line table:** Stores every input line without trailing `\r`/`\n` so diagnostics can display any line on demand (including earlier opening-delimiter lines).
- **String arena:** `diag_strdup()` tracks allocated token lexemes in a linked list freed in `diag_cleanup()`, preventing leaks during Bison error recovery.
- **Token history:** Records the previous and current token (`line`, `col`, `end_col`, `text`). When a semicolon is missing at the end of line 2 and Bison detects it at the start of line 3, diagnostics accurately point to line 2 immediately after the previous token.
- **Delimiter stack:** Tracks open `(`, `{`, `[` positions with a `reported` flag:
  - Immediately detects unmatched closing `)`, `}`, `]` and nesting mismatches.
  - Reports unclosed openers at EOF pointing to the exact opening line and column.
  - Prevents duplicate EOF/closing complaints for openers already flagged by the parser.
- **Deferred `yyerror()` buffer:** Bison invokes `yyerror()` *before* executing an `error` production's semantic action. By deferring generic `yyerror()` messages in a pending slot:
  - If a targeted recovery rule handles the error (e.g., missing `;` after a declaration or `return`), it cancels the pending generic message and emits a precise explanation and suggestion.
  - Otherwise, `diag_flush_pending_yyerror()` translates Bison's detailed message (e.g., missing `;`, missing `(` after `if`/`while`/`for`/`switch`, missing `]` or `)` using the delimiter stack, missing operand after an operator, stray `else`, unexpected EOF) into a structured diagnostic.

### 3. Lexer (`src/lexer.l`)
- Uses `%option noyywrap nounput noinput yylineno` for warning-free GCC compilation under `-std=c11 -Wall -Wextra -Wpedantic`.
- Uses `YY_USER_ACTION` to update `yylloc` and advance `lex_col`; resets `lex_col = 1` on every newline (including inside comments and strings).
- Uses exclusive start conditions `%x COMMENT` and `%x STRING` so unterminated multi-line comments and strings report their exact starting line and column.
- Skips standard C preprocessor directives (`#include`, `#define`, etc.) at the start of a line and flags unknown directives as lexical errors.
- Detects malformed floats (`12.34.56`), malformed hex (`0xZZ`, `0x`), digit-leading identifiers (`9var`), empty/multi-character/unterminated character literals, stray `*/`, and invalid characters (`@`, `$`, non-printable bytes).
- Uses non-cascading recovery tokens: invalid characters emit `INVALID_TOKEN` (accepted inside `primary` and `external_decl`), while malformed literals return their natural token class so parsing continues without spurious secondary errors.

### 4. Parser (`src/parser.y`)
- Compiled with `bison -d -Wall -Werror=conflicts-sr -Werror=conflicts-rr` — **strictly 0 shift/reduce and 0 reduce/reduce conflicts** and zero Bison warnings.
- **Dangling `else` resolution:** Solved via `%precedence LOWER_THAN_ELSE` / `%precedence ELSE` (and `IF ... %prec LOWER_THAN_ELSE`).
- **Expression precedence:** Matches C ordering from assignment (`=`, `+=`, `-=`, `*=`, `/=`, `%=`) through ternary (`? :`), logical (`||`, `&&`), equality (`==`, `!=`), relational (`<`, `>`, `<=`, `>=`), additive (`+`, `-`), multiplicative (`*`, `/`, `%`), unary (`!`, `+`, `-`, prefix `++`/`--`), and postfix (`++`, `--`, `[...]`, function calls).
- **Error recovery rules:**
  - `declaration: type init_declarator_list error` — reports missing semicolon without discarding the next line's token, enabling multiple consecutive missing semicolons to be caught.
  - `return_statement: RETURN error` — reports missing semicolon after `return`.
  - `statement: ELSE statement` — reports stray `else` cleanly without cascading into following statements.
  - `external_decl: error ';' | error '}'` and `block_item: error ';'` — panic-mode synchronization points to resume parsing after unexpected syntax errors.
- **Human-readable token aliases:** Every named token declares a quoted display string (e.g., `INT "'int'"`, `RETURN "'return'"`) so Bison's detailed messages read naturally.

---

## Build & Verification Design

- [Makefile](../Makefile) compiles with `-std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -O2`.
- Generated files live exclusively under `build/`.
- `tests/run_tests.sh` executes every valid and invalid test case, checking exit codes and expected diagnostic substrings without altering source files.
