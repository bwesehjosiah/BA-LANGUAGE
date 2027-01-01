#!/usr/bin/env sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
TMP="${TMPDIR:-/tmp}/bal-student-manager-2-test"
WORK="${TMPDIR:-/tmp}/bal-student-manager-2-work"
mkdir -p "$WORK"
trap 'rm -rf "$TMP" "$WORK"' EXIT
CC="${CC:-cc}"
"$CC" -std=c11 -Wall -Wextra "$ROOT/compiler/main.c" -o "$TMP" -ldl
cd "$WORK"
printf 'browser\n' | "$TMP" "$ROOT/examples/student_manager_2.bal" > "$WORK/run.log"
test -s "$WORK/student-manager-2.html"
grep -q "BA STUDENT MANAGER 2.0" "$WORK/student-manager-2.html"
grep -q "Student ID" "$WORK/student-manager-2.html"
grep -q "Add Student" "$WORK/student-manager-2.html"
grep -q "List Students" "$WORK/student-manager-2.html"
grep -q "Search Student" "$WORK/student-manager-2.html"
grep -q "Update Student" "$WORK/student-manager-2.html"
grep -q "Delete Student" "$WORK/student-manager-2.html"
grep -q "Browser preview only" "$WORK/student-manager-2.html"
grep -q "student_manager.db" "$WORK/run.log" || true
echo "BAL Student Manager 2 browser generation test passed"
