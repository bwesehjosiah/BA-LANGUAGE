#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-repl-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"

out="$(
  printf '%s\n' \
    'let total = 10' \
    'show(total)' \
    'total = total + 5' \
    'show(total)' \
    'function twice(value) {' \
    '  return value * 2' \
    '}' \
    'show(twice(total))' \
    'let count = 0' \
    'while count < 3 {' \
    '  count = count + 1' \
    '}' \
    'show(count)' \
    'exit' | "$TMP"
)"
printf '%s\n' "$out"
printf '%s\n' "$out" | awk '$NF == "10" { found=1 } END { exit !found }'
printf '%s\n' "$out" | awk '$NF == "15" { found=1 } END { exit !found }'
printf '%s\n' "$out" | awk '$NF == "30" { found=1 } END { exit !found }'
printf '%s\n' "$out" | awk '$NF == "3" { found=1 } END { exit !found }'
echo "BAL AST REPL tests passed."
