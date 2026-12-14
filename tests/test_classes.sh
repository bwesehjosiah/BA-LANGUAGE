#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
BIN="${TMPDIR:-/tmp}/bal-classes-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
out="$("$BIN" examples/classes.bal 2>"$BIN.err" | tail -n +5)"
printf '%s\n' "$out" | grep -Fqx "BAL class declaration parsed successfully!"
cat > "$BIN.duplicate.bal" <<'BAL'
class Person {
}
class Person {
}
BAL
if "$BIN" "$BIN.duplicate.bal" >"$BIN.duplicate.out" 2>&1; then
    echo "Expected duplicate class registration to fail." >&2
    exit 1
fi
grep -Fq "duplicate class 'Person'" "$BIN.duplicate.out"
rm -f "$BIN.duplicate.bal" "$BIN.duplicate.out" "$BIN.err"
echo "BAL class registration tests passed."
