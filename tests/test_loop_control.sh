#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-loop-control-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/loop_control.bal | tail -n +5)"
expected=$(printf 'Range break\n1\n2\n3\n4\nRange continue\n1\n2\n4\n5\nArray continue\n10\n30\n40\nWhile break\n1\n2\n3\nNested loops\n11\n21\nBreak and continue completed!')
[ "$out" = "$expected" ]
printf '%s\n' "$out"
echo "BAL break/continue tests passed."
