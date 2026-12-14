#!/usr/bin/env sh
set -eu

CC="${CC:-cc}"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o ${TMPDIR:-/tmp}/bal-test

output="$(${TMPDIR:-/tmp}/bal-test examples/functions.bal)"
printf '%s\n' "$output"

printf '%s\n' "$output" | grep -qx '19'
printf '%s\n' "$output" | grep -qx '30'

echo "BAL function tests passed."
