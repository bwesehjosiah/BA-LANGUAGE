#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-arrays-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/arrays.bal)"
printf '%s\n' "$out"
printf '%s\n' "$out" | grep -Fqx '[10, 20, 30, 40, 50]'
printf '%s\n' "$out" | grep -qx '10'
printf '%s\n' "$out" | grep -qx '30'
printf '%s\n' "$out" | grep -qx '5'
printf '%s\n' "$out" | grep -qx '2'
echo "BAL array tests passed."
