#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-input-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$(printf 'Josiah\nBA LANGUAGE\n' | "$TMP" examples/input.bal | tail -n +5)"
expected=$(printf 'BAL Interactive Input\nEnter your name: Josiah\nWhat are you learning? BA LANGUAGE\nInput completed!')
[ "$out" = "$expected" ]
printf '%s\n' "$out"
echo "BAL input() tests passed."
