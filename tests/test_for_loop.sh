#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-for-loop-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/for_loop.bal)"
printf '%s\n' "$out"
printf '%s\n' "$out" | grep -qx '10'
printf '%s\n' "$out" | grep -qx '20'
printf '%s\n' "$out" | grep -qx '30'
printf '%s\n' "$out" | grep -qx '40'
printf '%s\n' "$out" | grep -qx '50'
printf '%s\n' "$out" | grep -qx 'For loop completed!'
echo "BAL for-loop tests passed."
