#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
ROOT="$(pwd)"
TMP="${TMPDIR:-/tmp}/bal-file-handling-test"
WORK="$TMP-work"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
rm -rf "$WORK"
mkdir -p "$WORK"
cd "$WORK"
out="$("$TMP" "$ROOT/examples/file_handling.bal" | tail -n +5)"
expected=$(printf 'BAL File Handling\nHello from BAL! - BA LANGUAGE\nFile handling completed!')
[ "$out" = "$expected" ]
[ "$(cat data.txt)" = "Hello from BAL! - BA LANGUAGE" ]
if "$TMP" "$OLDPWD/examples/file_handling_invalid.bal" >"$TMP.out" 2>"$TMP.err"; then
    echo "Expected read_file() on a missing file to fail." >&2
    exit 1
fi
grep -q "read_file() could not open" "$TMP.err"
printf '%s\n' "$out"
echo "BAL file handling tests passed."
