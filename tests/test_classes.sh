#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
BIN="${TMPDIR:-/tmp}/bal-classes-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
out="$("$BIN" examples/classes.bal 2>"$BIN.err" | tail -n +5)"
expected=$(cat <<'OUT'
Josiah
20
1
Boi Achiver
21
Alice
20
1
1
OUT
)
[ "$out" = "$expected" ]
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
cat > "$BIN.missing-property.bal" <<'BAL'
class Person {
    let name = "Josiah"
}
let person = Person()
show(person.email)
BAL
if "$BIN" "$BIN.missing-property.bal" >"$BIN.missing-property.out" 2>&1; then
    echo "Expected missing property access to fail." >&2
    exit 1
fi
grep -Fq "has no property 'email'" "$BIN.missing-property.out"
cat > "$BIN.non-object.bal" <<'BAL'
let number = 10
show(number.value)
BAL
if "$BIN" "$BIN.non-object.bal" >"$BIN.non-object.out" 2>&1; then
    echo "Expected non-object property access to fail." >&2
    exit 1
fi
grep -Fq "property access requires an object" "$BIN.non-object.out"
rm -f "$BIN.duplicate.bal" "$BIN.duplicate.out" "$BIN.unknown.bal" "$BIN.unknown.out" "$BIN.missing-property.bal" "$BIN.missing-property.out" "$BIN.non-object.bal" "$BIN.non-object.out" "$BIN.err"
echo "BAL class property tests passed."
