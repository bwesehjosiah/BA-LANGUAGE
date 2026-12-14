#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-string-library-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/string_library.bal | tail -n +5)"
expected=$(printf 'BAL String Library\nHELLO BA LANGUAGE\nbal is powerful\nclean text\n1\n0\nI like BAL\n[red, green, blue]\n3\nred | green | blue\nBA LANGUAGE 2026\nString library completed!')
[ "$out" = "$expected" ]
printf '%s\n' "$out"
echo "BAL string library tests passed."
