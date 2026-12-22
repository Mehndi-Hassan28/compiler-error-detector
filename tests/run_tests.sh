#!/usr/bin/env bash
set -u

COMPILER="${1:-build/compiler}"

if [[ ! -x "$COMPILER" ]]; then
    echo "Error: compiler binary '$COMPILER' not found or not executable." >&2
    exit 2
fi

PASS=0
FAIL=0
TOTAL=0

run_valid_test() {
    local file="$1"
    local mode="${2:-file}"
    TOTAL=$((TOTAL + 1))

    local output rc
    if [[ "$mode" == "stdin" ]]; then
        output="$("$COMPILER" < "$file" 2>&1)"
        rc=$?
    else
        output="$("$COMPILER" "$file" 2>&1)"
        rc=$?
    fi

    if [[ $rc -eq 0 ]] && echo "$output" | grep -q "No lexical or syntax errors found."; then
        echo "[PASS] valid ($mode): $file"
        PASS=$((PASS + 1))
    else
        echo "[FAIL] valid ($mode): $file (exit=$rc)"
        echo "$output" | sed 's/^/    /'
        FAIL=$((FAIL + 1))
    fi
}

run_invalid_test() {
    local file="$1"
    shift
    TOTAL=$((TOTAL + 1))

    local output rc
    output="$("$COMPILER" "$file" 2>&1)"
    rc=$?

    local ok=1
    if [[ $rc -eq 0 ]]; then
        echo "[FAIL] invalid: $file (expected non-zero exit code, got 0)"
        ok=0
    fi

    for pattern in "$@"; do
        if ! echo "$output" | grep -qF -- "$pattern"; then
            echo "[FAIL] invalid: $file (missing expected text: '$pattern')"
            ok=0
        fi
    done

    if [[ $ok -eq 1 ]]; then
        echo "[PASS] invalid: $file"
        PASS=$((PASS + 1))
    else
        echo "$output" | sed 's/^/    /'
        FAIL=$((FAIL + 1))
    fi
}

echo "========================================"
echo "Running Compiler Error Detector Tests"
echo "Binary: $COMPILER"
echo "========================================"

# Existing baseline tests (both file arg and stdin)
run_valid_test "tests/valid.c" "file"
run_valid_test "tests/valid.c" "stdin"
run_invalid_test "tests/invalid.c" "Syntax Error: Missing semicolon." "Line: 2" "Suggestion:"

# Valid feature tests
for f in tests/valid/*.c; do
    run_valid_test "$f" "file"
done

# Invalid error-detection & recovery tests
run_invalid_test "tests/invalid/missing_semicolon_decl.c" \
    "Syntax Error: Missing semicolon." "Line: 2" "Suggestion:"
run_invalid_test "tests/invalid/missing_semicolon_return.c" \
    "Syntax Error: Missing semicolon." "Line: 3" "Suggestion:"
run_invalid_test "tests/invalid/multiple_missing_semicolons.c" \
    "Line: 2" "Line: 3" "2 error(s)"
run_invalid_test "tests/invalid/unclosed_brace.c" \
    "Unclosed brace '{'" "Line: 1" "Suggestion:"
run_invalid_test "tests/invalid/unmatched_closing_brace.c" \
    "Unmatched closing brace '}'" "Line: 5" "Suggestion:"
run_invalid_test "tests/invalid/unmatched_parenthesis.c" \
    "Missing closing parenthesis ')'." "Line: 3" "Suggestion:"
run_invalid_test "tests/invalid/unclosed_bracket.c" \
    "bracket '['" "Line: 2" "Suggestion:"
run_invalid_test "tests/invalid/invalid_tokens.c" \
    "Lexical Error: Invalid character '@'." \
    "Lexical Error: Invalid character '\$'." \
    "2 lexical"
run_invalid_test "tests/invalid/unterminated_string.c" \
    "Lexical Error: Unterminated string literal." "Line: 2" "Suggestion:"
run_invalid_test "tests/invalid/unterminated_comment.c" \
    "Lexical Error: Unterminated multi-line comment." "Line: 2" "Suggestion:"
run_invalid_test "tests/invalid/malformed_literals.c" \
    "Invalid floating-point literal '12.34.56'." \
    "Invalid token '9var'." \
    "Empty character literal." \
    "Multi-character literal." \
    "Invalid hexadecimal literal '0xZZ'."
run_invalid_test "tests/invalid/missing_condition_parens.c" \
    "Missing '(' after 'if'." "Line: 3" "Suggestion:"
run_invalid_test "tests/invalid/missing_operand.c" \
    "Missing expression or operand." "Line: 2" "Suggestion:"
run_invalid_test "tests/invalid/stray_else.c" \
    "Unexpected 'else' without matching 'if'." "Line: 3" "Suggestion:"
run_invalid_test "tests/invalid/mixed_errors.c" \
    "Syntax Error: Missing semicolon." \
    "Lexical Error: Invalid character '@'." \
    "Unmatched closing brace '}'" \
    "Suggestion:"

echo "========================================"
echo "Summary: $PASS passed, $FAIL failed (out of $TOTAL tests)"
echo "========================================"

if [[ $FAIL -ne 0 ]]; then
    exit 1
fi
exit 0
