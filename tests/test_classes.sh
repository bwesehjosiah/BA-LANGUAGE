#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
BIN="${TMPDIR:-/tmp}/bal-classes-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
out="$("$BIN" examples/classes.bal 2>"$BIN.err" | tail -n +5)"
expected=$(cat <<'OUT'
Josiah
21
Alice
19
Boi Achiver
21
1
1
OUT
)
[ "$out" = "$expected" ]
cat > "$BIN.no-init.bal" <<'BAL'
class Person {
    let name = "Josiah"
}
let person = Person("Alice")
BAL
if "$BIN" "$BIN.no-init.bal" >"$BIN.no-init.out" 2>&1; then echo "Expected constructor argument error." >&2; exit 1; fi
grep -Fq "has no init() constructor" "$BIN.no-init.out"
cat > "$BIN.missing-method.bal" <<'BAL'
class Person {
}
let person = Person()
person.fly()
BAL
if "$BIN" "$BIN.missing-method.bal" >"$BIN.missing-method.out" 2>&1; then echo "Expected missing method error." >&2; exit 1; fi
grep -Fq "has no method 'fly'" "$BIN.missing-method.out"
rm -f "$BIN.err" "$BIN.no-init.bal" "$BIN.no-init.out" "$BIN.missing-method.bal" "$BIN.missing-method.out"
echo "BAL constructor and method tests passed."
