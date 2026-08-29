#!/usr/bin/env bash

# Compile with debugging symbols
gcc -g harness.c -o harness

if [ $? -ne 0 ]; then
    echo "Compilation failed!"
    exit 1
fi

echo "Running Valgrind Memory Leak Test..."
echo "----------------------------------------"

# Pipe test inputs through valgrind leak checker
printf "hello\ncalc 4 * 3\nexit\n" | valgrind --leak-check=full --error-exitcode=1 ./harness

if [ $? -eq 0 ]; then
    echo "----------------------------------------"
    echo "SUCCESS: No memory leaks detected!"
else
    echo "----------------------------------------"
    echo "FAIL: Valgrind detected memory leaks."
fi

rm -f harness