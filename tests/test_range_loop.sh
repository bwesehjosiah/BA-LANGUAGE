#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-range-loop-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/range_loop.bal | tail -n +5)"
printf '%s\n' "$out"
printf '%s\n' "$out" | grep -Fqx 'Ascending range'
printf '%s\n' "$out" | grep -Fqx 'Descending range'
for value in 1 2 3 4 5; do
    printf '%s\n' "$out" | grep -qx "$value"
done
printf '%s\n' "$out" | grep -Fqx 'Range loops completed!'
expected=$(printf 'Ascending range\n1\n2\n3\n4\n5\nDescending range\n5\n4\n3\n2\n1\nRange loops completed!')
[ "$out" = "$expected" ]
echo "BAL numeric range tests passed."
