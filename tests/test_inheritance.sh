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
cat > "$BIN.super.bal" <<'BAL'
class Base {
    let name = "Unknown"
    function init(name) {
        this.name = name
    }
    function speak() {
        show("Base speaks")
    }
}
class Middle extends Base {
    function init(name) {
        super.init(name)
    }
    function speak() {
        super.speak()
        show("Middle speaks")
    }
}
class Leaf extends Middle {
}
let item = Leaf("Buddy")
item.speak()
show(item.name)
BAL
out="$("$BIN" "$BIN.super.bal" 2>"$BIN.super.err" | tail -n +5)"
expected=$(cat <<'OUT'
Base speaks
Middle speaks
Buddy
OUT
)
[ "$out" = "$expected" ]
cat > "$BIN.bad-super.bal" <<'BAL'
class Parent {
}
class Child extends Parent {
    function test() {
        super.missing()
    }
}
let item = Child()
item.test()
BAL
if "$BIN" "$BIN.bad-super.bal" >"$BIN.bad-super.out" 2>&1; then
    echo "Expected unknown super method to fail." >&2
    exit 1
fi
grep -Fq "has no instance method 'missing'" "$BIN.bad-super.out"
rm -f "$BIN.err" "$BIN.override.bal" "$BIN.override.err" "$BIN.bad-parent.bal" "$BIN.bad-parent.out" "$BIN.super.bal" "$BIN.super.err" "$BIN.bad-super.bal" "$BIN.bad-super.out"
echo "BAL inheritance and super tests passed."
