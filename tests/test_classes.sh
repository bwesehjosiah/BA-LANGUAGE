#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
BIN="${TMPDIR:-/tmp}/bal-classes-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
out="$("$BIN" examples/classes.bal 2>"$BIN.err" | tail -n +5)"
printf '%s\n' "$out" | grep -Fqx "BAL class declaration parsed successfully!"
printf '%s\n' "$out" | grep -Fqx "<Person object #1>"
printf '%s\n' "$out" | grep -Fqx "<Person object #2>"
[ "$(printf '%s\n' "$out" | grep -Fc '1')" -eq 2 ]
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
cat > "$BIN.unknown.bal" <<'BAL'
let person = Unknown()
BAL
if "$BIN" "$BIN.unknown.bal" >"$BIN.unknown.out" 2>&1; then
    echo "Expected unknown class construction to fail." >&2
    exit 1
fi
grep -Fq "unknown function 'Unknown'" "$BIN.unknown.out"
rm -f "$BIN.duplicate.bal" "$BIN.duplicate.out" "$BIN.unknown.bal" "$BIN.unknown.out" "$BIN.err"
echo "BAL class and object instantiation tests passed."
