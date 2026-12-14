#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-type-conversion-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out="$("$TMP" examples/type_conversion.bal | tail -n +5)"
expected=$(printf 'BAL Type Conversion\n50\n-12\n42.5\n2026\nType conversion completed!')
[ "$out" = "$expected" ]
printf '%s\n' "$out"
if "$TMP" examples/type_conversion_invalid.bal >"$TMP.out" 2>"$TMP.err"; then
    echo "Expected invalid numeric conversion to fail." >&2
    exit 1
fi
grep -q "to_number() received invalid numeric text" "$TMP.err"
echo "BAL type conversion tests passed."
