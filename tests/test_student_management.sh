#!/usr/bin/env sh
set -eu

CC="${CC:-cc}"
ROOT="$(pwd)"
TMP="${TMPDIR:-/tmp}/bal-student-management-test"
WORK="$TMP-work"

# Match the project's existing test builds: warnings are visible, but legacy
# warnings in the compiler do not prevent this application test from running.
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
rm -rf "$WORK"
mkdir -p "$WORK"
cd "$WORK"

out="$(printf '1\nSTU001\nAda Lovelace\nComputer Science\n100\n2\n3\nSTU001\n4\nSTU001\n1\nAda Byron\n3\nSTU001\n5\nSTU001\n3\nSTU001\n0\n' | "$TMP" "$ROOT/examples/student_management.bal" | tail -n +5)"

printf '%s\n' "$out" | grep -q "Student added successfully."
printf '%s\n' "$out" | grep -q "Student found:"
printf '%s\n' "$out" | grep -q "Student name updated."
printf '%s\n' "$out" | grep -q "Ada Byron"
printf '%s\n' "$out" | grep -q "Student record deleted."
printf '%s\n' "$out" | grep -q "This student record has been deleted."
printf '%s\n' "$out" | grep -q "Student Management System closed."

echo "BAL Student Management System integration test passed."
