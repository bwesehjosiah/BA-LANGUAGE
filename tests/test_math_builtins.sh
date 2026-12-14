#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-math-builtins-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/math_library.bal | tail -n +5)"
expected=$(printf 'BAL Math Library\n9\n32\n12\n5\n-5\n4\n5\n3\n7\n5\nMath library completed!')
[ "$out" = "$expected" ]
printf '%s\n' "$out"
echo "BAL math built-in tests passed."
