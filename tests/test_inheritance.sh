#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
BIN="${TMPDIR:-/tmp}/bal-inheritance-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
out="$("$BIN" examples/inheritance.bal 2>"$BIN.err" | tail -n +5)"
expected=$(cat <<'OUT'
Animal speaks
Woof!
Buddy
Mixed
1
OUT
)
[ "$out" = "$expected" ]
cat > "$BIN.override.bal" <<'BAL'
class Base {
    function greet() { show("base") }
}
class Child extends Base {
    function greet() { show("child") }
}
let item = Child()
item.greet()
BAL
out="$("$BIN" "$BIN.override.bal" 2>"$BIN.override.err" | tail -n +5)"
[ "$out" = "child" ]
cat > "$BIN.bad-parent.bal" <<'BAL'
class Child extends Missing {
}
BAL
if "$BIN" "$BIN.bad-parent.bal" >"$BIN.bad-parent.out" 2>&1; then
    echo "Expected unknown parent class to fail." >&2
    exit 1
fi
grep -Fq "parent class 'Missing' must be declared before" "$BIN.bad-parent.out"
rm -f "$BIN.err" "$BIN.override.bal" "$BIN.override.err" "$BIN.bad-parent.bal" "$BIN.bad-parent.out"
echo "BAL inheritance tests passed."
