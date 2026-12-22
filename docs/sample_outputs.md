# Sample Outputs

All outputs below were captured verbatim by running `./build/compiler` and `make test` after a clean rebuild (`make rebuild`).

---

## 1. Valid Program (`tests/valid.c`)

Command: `./build/compiler tests/valid.c` (exit code `0`)

```text
Compiler Error Detector
Analyzing: tests/valid.c
----------------------------------------

----------------------------------------
Analysis completed: No lexical or syntax errors found.
```

---

## 2. Missing Semicolon After Declaration (`tests/invalid/missing_semicolon_decl.c`)

Command: `./build/compiler tests/invalid/missing_semicolon_decl.c` (exit code `1`)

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

---

## 3. Multiple Missing Semicolons — Error Recovery (`tests/invalid/multiple_missing_semicolons.c`)

Command: `./build/compiler tests/invalid/multiple_missing_semicolons.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/multiple_missing_semicolons.c
----------------------------------------

Syntax Error: Missing semicolon.
File: tests/invalid/multiple_missing_semicolons.c
Line: 2, Column: 15
    2 |     int a = 10
      |               ^
Explanation: Variable declarations must end with ';'. Found 'int' on line 3 after '10'.
Suggestion: Add ';' after the variable declaration.

Syntax Error: Missing semicolon.
File: tests/invalid/multiple_missing_semicolons.c
Line: 3, Column: 15
    3 |     int b = 20
      |               ^
Explanation: Variable declarations must end with ';'. Found 'int' on line 4 after '20'.
Suggestion: Add ';' after the variable declaration.

----------------------------------------
Analysis failed: 2 error(s) found (0 lexical, 2 syntax, 0 warning(s)).
```

---

## 4. Invalid Characters (`tests/invalid/invalid_tokens.c`)

Command: `./build/compiler tests/invalid/invalid_tokens.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/invalid_tokens.c
----------------------------------------

Lexical Error: Invalid character '@'.
File: tests/invalid/invalid_tokens.c
Line: 2, Column: 13
    2 |     int a = @;
      |             ^
Explanation: The character '@' (ASCII 64) is not valid in this C-like language outside strings or comments.
Suggestion: Remove or replace the invalid character, or enclose it inside quotes if it is meant as text.

Lexical Error: Invalid character '$'.
File: tests/invalid/invalid_tokens.c
Line: 3, Column: 13
    3 |     int b = $;
      |             ^
Explanation: The character '$' (ASCII 36) is not valid in this C-like language outside strings or comments.
Suggestion: Remove or replace the invalid character, or enclose it inside quotes if it is meant as text.

----------------------------------------
Analysis failed: 2 error(s) found (2 lexical, 0 syntax, 0 warning(s)).
```

---

## 5. Malformed Literals (`tests/invalid/malformed_literals.c`)

Command: `./build/compiler tests/invalid/malformed_literals.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/malformed_literals.c
----------------------------------------

Lexical Error: Invalid floating-point literal '12.34.56'.
File: tests/invalid/malformed_literals.c
Line: 2, Column: 15
    2 |     float x = 12.34.56;
      |               ^
Explanation: The number '12.34.56' contains more than one decimal point.
Suggestion: Remove the extra decimal point (e.g., 12.34).

Lexical Error: Invalid token '9var'.
File: tests/invalid/malformed_literals.c
Line: 3, Column: 9
    3 |     int 9var = 5;
      |         ^
Explanation: An identifier cannot start with a digit, and '9var' is not a valid numeric literal.
Suggestion: Rename the identifier so it starts with a letter or '_', or insert an operator between the number and name.

Lexical Error: Empty character literal.
File: tests/invalid/malformed_literals.c
Line: 4, Column: 15
    4 |     char c1 = '';
      |               ^
Explanation: A character literal '' must contain exactly one character or escape sequence.
Suggestion: Place a character inside single quotes (e.g., 'a' or '\0').

Lexical Error: Multi-character literal.
File: tests/invalid/malformed_literals.c
Line: 5, Column: 15
    5 |     char c2 = 'ab';
      |               ^
Explanation: Character literal 'ab' contains more than one character.
Suggestion: Use double quotes for strings ("...") or a single character inside single quotes.

Lexical Error: Invalid hexadecimal literal '0xZZ'.
File: tests/invalid/malformed_literals.c
Line: 6, Column: 13
    6 |     int h = 0xZZ;
      |             ^
Explanation: Hexadecimal numbers may only contain digits 0-9 and letters a-f/A-F.
Suggestion: Fix the invalid digit in the hexadecimal literal.

----------------------------------------
Analysis failed: 5 error(s) found (5 lexical, 0 syntax, 0 warning(s)).
```

---

## 6. Unclosed Delimiters (`unclosed_brace.c`, `unclosed_bracket.c`, `unmatched_closing_brace.c`)

Command: `./build/compiler tests/invalid/unclosed_brace.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/unclosed_brace.c
----------------------------------------

Syntax Error: Unclosed brace '{'.
File: tests/invalid/unclosed_brace.c
Line: 1, Column: 12
    1 | int main() {
      |            ^
Explanation: The brace '{' opened at line 1 was never closed before the end of the file.
Suggestion: Add the matching closing '}' before the end of the block or file.

----------------------------------------
Analysis failed: 1 error(s) found (0 lexical, 1 syntax, 0 warning(s)).
```

Command: `./build/compiler tests/invalid/unclosed_bracket.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/unclosed_bracket.c
----------------------------------------

Syntax Error: Missing closing bracket ']'.
File: tests/invalid/unclosed_bracket.c
Line: 2, Column: 14
    2 |     int arr[5;
      |              ^
Explanation: Expected closing ']' to match '[' opened at line 2 before ';'.
Suggestion: Add the missing ']' to close the array size or index expression.
Note (Line 2, Column 12): Opening bracket '[' is here.
    2 |     int arr[5;
      |            ^

----------------------------------------
Analysis failed: 1 error(s) found (0 lexical, 1 syntax, 0 warning(s)).
```

Command: `./build/compiler tests/invalid/unmatched_closing_brace.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/unmatched_closing_brace.c
----------------------------------------

Syntax Error: Unmatched closing brace '}'.
File: tests/invalid/unmatched_closing_brace.c
Line: 5, Column: 1
    5 | }
      | ^
Explanation: Found '}' without a corresponding opening '{'.
Suggestion: Remove the extra '}' or add the missing opening '{' earlier.

----------------------------------------
Analysis failed: 1 error(s) found (0 lexical, 1 syntax, 0 warning(s)).
```

---

## 7. Unterminated String & Multi-Line Comment

Command: `./build/compiler tests/invalid/unterminated_string.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/unterminated_string.c
----------------------------------------

Lexical Error: Unterminated string literal.
File: tests/invalid/unterminated_string.c
Line: 2, Column: 20
    2 |     char msg[20] = "hello world;
      |                    ^
Explanation: A double-quoted string literal reached the end of the line without a closing '"'.
Suggestion: Add a closing '"' at the end of the string.

----------------------------------------
Analysis failed: 1 error(s) found (1 lexical, 0 syntax, 0 warning(s)).
```

Command: `./build/compiler tests/invalid/unterminated_comment.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/unterminated_comment.c
----------------------------------------

Lexical Error: Unterminated multi-line comment.
File: tests/invalid/unterminated_comment.c
Line: 2, Column: 5
    2 |     /* This comment is never closed
      |     ^
Explanation: A '/*' comment started here was never closed with '*/' before end of file.
Suggestion: Add '*/' to close the comment.

Syntax Error: Unclosed brace '{'.
File: tests/invalid/unterminated_comment.c
Line: 1, Column: 12
    1 | int main() {
      |            ^
Explanation: The brace '{' opened at line 1 was never closed before the end of the file.
Suggestion: Add the matching closing '}' before the end of the block or file.

----------------------------------------
Analysis failed: 2 error(s) found (1 lexical, 1 syntax, 0 warning(s)).
```

---

## 8. Mixed Errors in One Pass (`tests/invalid/mixed_errors.c`)

Command: `./build/compiler tests/invalid/mixed_errors.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/mixed_errors.c
----------------------------------------

Syntax Error: Missing semicolon.
File: tests/invalid/mixed_errors.c
Line: 2, Column: 15
    2 |     int a = 10
      |               ^
Explanation: Variable declarations must end with ';'. Found 'int' on line 3 after '10'.
Suggestion: Add ';' after the variable declaration.

Lexical Error: Invalid character '@'.
File: tests/invalid/mixed_errors.c
Line: 3, Column: 13
    3 |     int b = @;
      |             ^
Explanation: The character '@' (ASCII 64) is not valid in this C-like language outside strings or comments.
Suggestion: Remove or replace the invalid character, or enclose it inside quotes if it is meant as text.

Syntax Error: Unmatched closing brace '}'.
File: tests/invalid/mixed_errors.c
Line: 6, Column: 1
    6 | }
      | ^
Explanation: Found '}' without a corresponding opening '{'.
Suggestion: Remove the extra '}' or add the missing opening '{' earlier.

----------------------------------------
Analysis failed: 3 error(s) found (1 lexical, 2 syntax, 0 warning(s)).
```

---

## 9. Missing Operand, Stray `else`, and Missing `if` Parentheses

Command: `./build/compiler tests/invalid/missing_operand.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/missing_operand.c
----------------------------------------

Syntax Error: Missing expression or operand.
File: tests/invalid/missing_operand.c
Line: 2, Column: 13
    2 |     int a = ;
      |             ^
Explanation: Found ';' right after '=' where an expression or operand was expected.
Suggestion: Provide a value, variable, or sub-expression after the operator.

----------------------------------------
Analysis failed: 1 error(s) found (0 lexical, 1 syntax, 0 warning(s)).
```

Command: `./build/compiler tests/invalid/stray_else.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/stray_else.c
----------------------------------------

Syntax Error: Unexpected 'else' without matching 'if'.
File: tests/invalid/stray_else.c
Line: 3, Column: 5
    3 |     else {
      |     ^
Explanation: An 'else' clause must immediately follow an 'if' statement.
Suggestion: Check for a stray semicolon after 'if (...)', missing braces, or a missing 'if' statement.

----------------------------------------
Analysis failed: 1 error(s) found (0 lexical, 1 syntax, 0 warning(s)).
```

Command: `./build/compiler tests/invalid/missing_condition_parens.c` (exit code `1`)

```text
Compiler Error Detector
Analyzing: tests/invalid/missing_condition_parens.c
----------------------------------------

Syntax Error: Missing '(' after 'if'.
File: tests/invalid/missing_condition_parens.c
Line: 3, Column: 8
    3 |     if x > 0 {
      |        ^
Explanation: The condition or header of a 'if' statement must be enclosed in parentheses.
Suggestion: Add '(' immediately after 'if' and a matching ')' after its condition.

Syntax Error: Unexpected 'return'.
File: tests/invalid/missing_condition_parens.c
Line: 6, Column: 5
    6 |     return 0;
      |     ^
Explanation: syntax error, unexpected 'return'
Suggestion: Review the statement near line 6 for typos, missing operators, or misplaced punctuation.

Syntax Error: Unexpected '}'.
File: tests/invalid/missing_condition_parens.c
Line: 7, Column: 1
    7 | }
      | ^
Explanation: syntax error, unexpected '}'
Suggestion: Review the statement near line 7 for typos, missing operators, or misplaced punctuation.

----------------------------------------
Analysis failed: 3 error(s) found (0 lexical, 3 syntax, 0 warning(s)).
```

---

## 10. Automated Test Suite (`make test`)

```text
bash tests/run_tests.sh build/compiler
========================================
Running Compiler Error Detector Tests
Binary: build/compiler
========================================
[PASS] valid (file): tests/valid.c
[PASS] valid (stdin): tests/valid.c
[PASS] invalid: tests/invalid.c
[PASS] valid (file): tests/valid/comments_and_preprocessor.c
[PASS] valid (file): tests/valid/control_flow.c
[PASS] valid (file): tests/valid/functions_and_calls.c
[PASS] valid (file): tests/valid/operators_and_expressions.c
[PASS] valid (file): tests/valid/variables_and_arrays.c
[PASS] invalid: tests/invalid/missing_semicolon_decl.c
[PASS] invalid: tests/invalid/missing_semicolon_return.c
[PASS] invalid: tests/invalid/multiple_missing_semicolons.c
[PASS] invalid: tests/invalid/unclosed_brace.c
[PASS] invalid: tests/invalid/unmatched_closing_brace.c
[PASS] invalid: tests/invalid/unmatched_parenthesis.c
[PASS] invalid: tests/invalid/unclosed_bracket.c
[PASS] invalid: tests/invalid/invalid_tokens.c
[PASS] invalid: tests/invalid/unterminated_string.c
[PASS] invalid: tests/invalid/unterminated_comment.c
[PASS] invalid: tests/invalid/malformed_literals.c
[PASS] invalid: tests/invalid/missing_condition_parens.c
[PASS] invalid: tests/invalid/missing_operand.c
[PASS] invalid: tests/invalid/stray_else.c
[PASS] invalid: tests/invalid/mixed_errors.c
========================================
Summary: 23 passed, 0 failed (out of 23 tests)
========================================
```
