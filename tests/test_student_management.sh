#!/usr/bin/env sh
set -eu

CC="${CC:-cc}"
ROOT="$(pwd)"
TMP="${TMPDIR:-/tmp}/bal-student-management-test"
WORK="$TMP-work"

# Match the project's existing test builds: legacy compiler warnings are visible,
# but they do not prevent this application integration test from running.
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
rm -rf "$WORK"
mkdir -p "$WORK"
cd "$WORK"

# Add a record, exit, and verify it is written to disk.
out1="$(printf '1\nSTU001\nAda Lovelace\nComputer Science\n100\n0\n' | "$TMP" "$ROOT/examples/student_management.bal" | tail -n +5)"
[ -s students.db ]
printf '%s\n' "$out1" | grep -q "Student added successfully."

# Start a fresh process and verify the record survived; then update it.
out2="$(printf '2\n4\nSTU001\n1\nAda Byron\n0\n' | "$TMP" "$ROOT/examples/student_management.bal" | tail -n +5)"
printf '%s\n' "$out2" | grep -q "Ada Lovelace"
printf '%s\n' "$out2" | grep -q "Student name updated."

# Restart again: verify the update persisted, then soft-delete the record.
out3="$(printf '3\nSTU001\n5\nSTU001\n0\n' | "$TMP" "$ROOT/examples/student_management.bal" | tail -n +5)"
printf '%s\n' "$out3" | grep -q "Ada Byron"
printf '%s\n' "$out3" | grep -q "Student record deleted."

# A final fresh process must load the deleted status too.
out4="$(printf '3\nSTU001\n0\n' | "$TMP" "$ROOT/examples/student_management.bal" | tail -n +5)"
printf '%s\n' "$out4" | grep -q "This student record has been deleted."

printf '%s\n' "$out1" "$out2" "$out3" "$out4" | grep -q "Student Management System closed."
echo "BAL Student Management persistence integration test passed."
