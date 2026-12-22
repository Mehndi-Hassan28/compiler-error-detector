# Compiler Error Detector

A Compiler Design Project-Based Learning (PBL) tool built with **C, Flex, Bison, GCC, and GNU Make** that detects lexical and syntax errors in C-like programs and reports clear explanations, source snippets, caret pointers, and correction suggestions.

- **Project Title:** Compiler Error Detector
- **Student:** Mehndi Hassan
- **Department:** CSE
- **Subject:** Compiler Design
- **Topic:** Detects Programming Errors and Provides Meaningful Correction Suggestions

---

## Features

- **Lexical error detection (`src/lexer.l`):**
  - Invalid and non-printable characters (for example, `@`, `$`)
  - Unterminated string literals (`"hello`)
  - Unterminated multi-line comments (`/* ...`) and stray `*/`
  - Empty, multi-character, and unterminated character literals (`''`, `'ab'`, `'a`)
  - Malformed numeric literals (`12.34.56`, `0xZZ`, `0x`) and digit-leading identifiers (`9var`)
  - Unknown preprocessor directives
- **Syntax error detection (`src/parser.y`):**
  - Conflict-free LALR(1) grammar with 0 shift/reduce conflicts and 0 reduce/reduce conflicts (enforced with Bison `-Werror=conflicts-sr -Werror=conflicts-rr`)
  - Missing semicolons after variable declarations and `return` statements
  - Unclosed or unmatched `()`, `{}`, and `[]` with opening-line context notes
  - Missing parentheses after `if`, `while`, `for`, and `switch`
  - Missing operands or expressions after operators (`int a = ;`)
  - Stray `else` without a matching `if`
  - Unexpected end-of-file diagnostics
- **Actionable diagnostics (`src/diagnostics.h`, `src/diagnostics.c`):**
  - Reports error category, exact line and column, source-line snippet with a `^` caret pointer, explanation, and correction suggestion
  - Uses a deferred `yyerror` slot to avoid duplicate messages when targeted recovery rules fire
- **Error recovery:**
  - Targeted recovery on declarations, `return`, and `else`
  - Panic-mode synchronization on `;` and `}` so multiple errors can be reported in a single pass
- **Command-line interface (`src/main.c`):**
  - Accepts either a source file path argument or standard input (`stdin`)
  - Returns exit code `0` when no errors are found (or when displaying `--help`)
  - Returns exit code `1` when lexical or syntax errors are detected
  - Returns exit code `2` for invalid CLI arguments or file/input I/O errors

---

## Supported C-Like Constructs

This tool targets a common C-like subset rather than full ISO C:

- **Types and qualifiers:** `int`, `float`, `double`, `char`, `void`, `const`
- **Functions:** prototypes, definitions, `void` or typed parameters, array parameters, recursive and nested calls
- **Variables and arrays:** multiple declarators, initializers, 1D/2D arrays, initializer lists (including trailing commas), string/char/hex/scientific-float literals, `sizeof`
- **Control flow:** `if` / `else if` / `else`, `while`, `do-while`, `for` (empty, expression, or declaration init), `switch` / `case` / `default`, `break`, `continue`, `return`, compound blocks, empty statements
- **Operators:** arithmetic (`+`, `-`, `*`, `/`, `%`), relational (`<`, `>`, `<=`, `>=`, `==`, `!=`), logical (`&&`, `||`, `!`), unary (`+`, `-`, `++`, `--`), postfix (`++`, `--`), assignment (`=`, `+=`, `-=`, `*=`, `/=`, `%=`), ternary (`? :`)
- **Comments and preprocessor:** `//` single-line comments, `/* ... */` multi-line comments, and skipping standard directives (`#include`, `#define`, `#ifdef`, `#ifndef`, `#if`, `#else`, `#elif`, `#endif`, `#undef`, `#pragma`, `#line`)

---

## Architecture

The project uses a modular pipeline that separates input handling, lexical scanning, parsing, and diagnostic reporting. All generated files are placed in `build/`.

```text
Source File / stdin
        |
        v
  [src/main.c]
  Loads full input into memory (file path or stdin)
        |
        +---> Source line table ---> Snippet + '^' caret rendering
        |
        v
  [src/lexer.l] (Flex)
  - Line/column tracking via yylloc
  - Exclusive start conditions: COMMENT, STRING, CHARLIT
  - Lexical error detection and recovery
        |
        v  (tokens + YYLTYPE + yylval.str)
  [src/parser.y] (Bison, LALR(1), 0 conflicts)
  - C-like grammar with human-readable token aliases
  - Targeted error rules + panic-mode sync (';', '}')
        |
        v
  [src/diagnostics.c / src/diagnostics.h]
  - Deferred yyerror handling (avoids duplicate messages)
  - Token history for accurate missing-semicolon locations
  - Delimiter stack for unmatched/unclosed (), {}, []
  - Summary report and exit code (0 = pass, 1 = errors, 2 = I/O)
```

See [docs/architecture.md](docs/architecture.md) for a detailed walkthrough of the pipeline and error-recovery strategy.

---

## Project Structure

```text
compiler-error-detector/
|-- .gitignore
|-- Makefile                  # Builds into build/ and runs automated tests
|-- README.md
|-- build/                    # Generated parser/lexer C files and compiler binary
|   |-- compiler
|   |-- lex.yy.c
|   |-- parser.tab.c
|   `-- parser.tab.h
|-- docs/
|   |-- architecture.md       # Pipeline design and error-recovery strategy
|   `-- sample_outputs.md     # Captured diagnostic outputs from test runs
|-- src/
|   |-- diagnostics.c         # Source buffering, caret rendering, suggestions
|   |-- diagnostics.h         # Diagnostic API, token history, delimiter stack
|   |-- lexer.l               # Flex scanner with line/column tracking
|   |-- main.c                # CLI entry point (file argument and stdin)
|   `-- parser.y              # Conflict-free Bison grammar and recovery rules
`-- tests/
    |-- invalid.c             # Baseline invalid test
    |-- run_tests.sh          # Automated test runner (Bash)
    |-- valid.c               # Baseline valid test
    |-- invalid/              # Lexical, syntax, and recovery tests (15 files)
    |   |-- invalid_tokens.c
    |   |-- malformed_literals.c
    |   |-- missing_condition_parens.c
    |   |-- missing_operand.c
    |   |-- missing_semicolon_decl.c
    |   |-- missing_semicolon_return.c
    |   |-- mixed_errors.c
    |   |-- multiple_missing_semicolons.c
    |   |-- stray_else.c
    |   |-- unclosed_brace.c
    |   |-- unclosed_bracket.c
    |   |-- unmatched_closing_brace.c
    |   |-- unmatched_parenthesis.c
    |   |-- unterminated_comment.c
    |   `-- unterminated_string.c
    `-- valid/                # Valid C-like construct tests (5 files)
        |-- comments_and_preprocessor.c
        |-- control_flow.c
        |-- functions_and_calls.c
        |-- operators_and_expressions.c
        `-- variables_and_arrays.c
```

---

## Installation

### Prerequisites

Install a C compiler, Flex, Bison, GNU Make, and Bash. Verified tool versions on this system:

- `gcc` (tested with GCC 16.1.1)
- `flex` (tested with Flex 2.6.4)
- `bison` (tested with Bison 3.8.2)
- `make` (tested with GNU Make 4.4.1)
- `bash` (required by `tests/run_tests.sh`)

### Installing Dependencies on Linux

Ubuntu / Debian:

```bash
sudo apt update && sudo apt install -y gcc flex bison make
```

Fedora:

```bash
sudo dnf install -y gcc flex bison make
```

Arch Linux:

```bash
sudo pacman -S gcc flex bison make
```

---

## Build

The `Makefile` compiles with `-std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -O2` and writes all generated files (`parser.tab.c`, `parser.tab.h`, `lex.yy.c`, and `compiler`) into `build/`.

```bash
# Incremental build
make

# Clean and rebuild from scratch
make rebuild

# Remove build/ artifacts
make clean
```

---

## Usage

```bash
# Analyze a source file
./build/compiler tests/valid.c
./build/compiler tests/invalid.c

# Analyze input from standard input
./build/compiler < tests/invalid.c

# Show CLI help
./build/compiler --help
```

### Example Diagnostic Output

Input (`tests/invalid/missing_semicolon_decl.c`):

```c
int main() {
    int a = 10
    return a;
}
```

Output (exit code `1`):

```text
Compiler Error Detector
Analyzing: tests/invalid/missing_semicolon_decl.c
----------------------------------------

Syntax Error: Missing semicolon.
File: tests/invalid/missing_semicolon_decl.c
Line: 2, Column: 15
    2 |     int a = 10
      |               ^
Explanation: Variable declarations must end with ';'. Found 'return' on line 3 after '10'.
Suggestion: Add ';' after the variable declaration.

----------------------------------------
Analysis failed: 1 error(s) found (0 lexical, 1 syntax, 0 warning(s)).
```

See [docs/sample_outputs.md](docs/sample_outputs.md) for additional captured outputs.

---

## Testing

Run the automated test suite:

```bash
make test
```

You can also invoke the test runner directly with an already-built binary:

```bash
bash tests/run_tests.sh build/compiler
```

### Actual Test Result

```text
Summary: 23 passed, 0 failed (out of 23 tests)
```

Test coverage across the 23 tests:

- 2 baseline valid checks (`tests/valid.c` via file argument and `stdin`)
- 1 baseline invalid check (`tests/invalid.c`)
- 5 valid construct tests in `tests/valid/`
- 15 invalid lexical, syntax, and multi-error recovery tests in `tests/invalid/`

---

## Limitations

- **Not full ISO C:** Features such as `struct`, `union`, `enum`, `typedef`, pointers and address-of operators (`*x`, `&x`), bitwise operators (`&`, `|`, `^`, `~`, `<<`, `>>`), type casts, `goto`, variadic functions, and function pointers are not supported.
- **No semantic analysis:** Type checking, undeclared-identifier detection, scope resolution, and constant evaluation are out of scope. This tool performs lexical and syntax analysis only.
- **Cascading errors on malformed block headers:** When a control-flow header such as `if (a > 5 {` or `if x > 0 {` is missing a parenthesis, the primary diagnostic is accurate, but panic-mode recovery synchronizing on `;` can emit secondary errors on following lines (for example, `return` or `}`).
- **Preprocessor directives are skipped, not expanded:** Standard directives such as `#include` and `#define` are ignored during lexing rather than preprocessed, so macro errors and missing header files are not detected.
- **Single-file input only:** Each invocation analyzes one source file or `stdin`; multi-file projects and cross-file dependencies are not handled.
- **No automatic code rewriting:** The tool suggests fixes in plain English but does not modify source files automatically.
