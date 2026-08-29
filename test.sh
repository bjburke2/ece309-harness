#!/usr/bin/env bash
#
# test.sh
# AI-generated (and human-reviewed) test script for harness.c
#
# Verifies:
#   1. The program compiles cleanly.
#   2. State management: "hello" triggers a greeting, "calc" triggers
#      the calculator tool, and "history" reflects prior turns.
#   3. Basic memory-leak check via valgrind, if it's installed.
#
# Usage: bash test.sh

set -uo pipefail

BINARY=./harness
SRC=harness.c
PASS=0
FAIL=0

pass() { echo "  PASS: $1"; PASS=$((PASS+1)); }
fail() { echo "  FAIL: $1"; FAIL=$((FAIL+1)); }

echo "== 1. Compiling $SRC =="
gcc -Wall -Wextra -std=c11 "$SRC" -o harness
if [ $? -eq 0 ]; then
    pass "Compilation succeeded with no errors"
else
    fail "Compilation failed"
    echo "Aborting further tests."
    exit 1
fi

echo
echo "== 2. Functional / state-management checks =="

# Feed a scripted conversation into the harness and capture output
OUTPUT=$(printf "hello\ncalc 3 + 4\nhistory\nexit\n" | $BINARY)

echo "$OUTPUT" | grep -qi "Hello there" \
    && pass "'hello' input produced the hardcoded greeting" \
    || fail "'hello' input did NOT produce the greeting"

echo "$OUTPUT" | grep -q "3 + 4 = 7" \
    && pass "'calc 3 + 4' correctly invoked the calculator tool (= 7)" \
    || fail "'calc 3 + 4' did not return the expected result"

echo "$OUTPUT" | grep -q "\[1\] You: hello" \
    && pass "conversation history recorded turn 1 correctly"  \
    || fail "conversation history missing turn 1"

echo "$OUTPUT" | grep -qi "Goodbye"  \
    && pass "'exit' triggered a safe shutdown" \
    || fail "'exit' did not shut the program down cleanly"

# Check the 5-turn cap: send 7 turns, make sure history only ever
# reports at most 5.
OUTPUT2=$(printf "one\ntwo\nthree\nfour\nfive\nsix\nseven\nhistory\nexit\n" | $BINARY)
COUNT=$(echo "$OUTPUT2" | grep -c "^\[.\] You:")
if [ "$COUNT" -le 5 ]; then
    pass "history never exceeds MAX_TURNS (found $COUNT stored turns)"
else
    fail "history exceeded MAX_TURNS (found $COUNT stored turns)"
fi

echo "$OUTPUT2" | grep -q "You: seven" \
    && pass "most recent turn ('seven') is retained after overflow" \
    || fail "most recent turn was dropped incorrectly"

echo "$OUTPUT2" | grep -q "You: one" \
    && fail "oldest turn ('one') should have been evicted but wasn't" \
    || pass "oldest turn ('one') was correctly evicted from history"

echo
echo "== 3. Memory-leak check =="
if command -v valgrind >/dev/null 2>&1; then
    LEAK_OUT=$(printf "hello\ncalc 5 * 5\nexit\n" | valgrind --leak-check=full --error-exitcode=1 $BINARY 2>&1)
    if echo "$LEAK_OUT" | grep -q "definitely lost: 0 bytes"; then
        pass "valgrind reports no definitely-lost memory"
    else
        fail "valgrind reported possible leaks (see output below)"
        echo "$LEAK_OUT" | grep -A3 "LEAK SUMMARY"
    fi
else
    echo "  valgrind not installed -- skipping formal leak check."
    echo "  (Manual review: harness.c mallocs exactly one ConversationHistory"
    echo "   and one Turn buffer in history_create(), both freed exactly once"
    echo "   in history_destroy(), which main() always calls before returning.)"
fi

echo
echo "================ SUMMARY ================"
echo "  Passed: $PASS"
echo "  Failed: $FAIL"
echo "==========================================="

if [ "$FAIL" -ne 0 ]; then
    exit 1
fi
exit 0
