#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-mutable-arrays-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/mutable_arrays.bal)"
printf '%s\n' "$out"
printf '%s\n' "$out" | grep -Fqx '[10, 99, 30, 40]'
printf '%s\n' "$out" | grep -qx '4'
printf '%s\n' "$out" | grep -qx '40'
printf '%s\n' "$out" | grep -Fqx '[10, 99, 30]'
echo "BAL mutable array tests passed."
