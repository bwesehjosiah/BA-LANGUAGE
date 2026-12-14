#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-ast-runtime-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/functions.bal)"
printf '%s\n' "$out" | grep -qx '19'
printf '%s\n' "$out" | grep -qx '30'
out="$("$TMP" examples/conditions.bal)"
printf '%s\n' "$out" | grep -qx 'You are an adult'
printf '%s\n' "$out" | grep -qx 'You passed'
out="$("$TMP" examples/loops.bal)"
printf '%s\n' "$out" | grep -qx '5'
printf '%s\n' "$out" | grep -qx 'Loop completed!'
out="$("$TMP" examples/hello.bal)"
printf '%s\n' "$out" | grep -qx 'Welcome to BA LANGUAGE'
echo "BAL AST runtime tests passed."
