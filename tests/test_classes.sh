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
grep -Fq "has no instance method 'fly'" "$BIN.missing-method.out"
rm -f "$BIN.err" "$BIN.no-init.bal" "$BIN.no-init.out" "$BIN.missing-method.bal" "$BIN.missing-method.out"
cat > "$BIN.access.bal" <<'BAL'
class Account {
    private let balance = 0
    private function adjust(amount) {
        this.balance = this.balance + amount
    }
    public function deposit(amount) {
        this.adjust(amount)
    }
    public function get_balance() {
        return this.balance
    }
}
let account = Account()
account.deposit(50)
show(account.get_balance())
BAL
access_out="$("$BIN" "$BIN.access.bal" 2>"$BIN.access.err" | tail -n +5)"
[ "$access_out" = "50" ]
cat > "$BIN.private-read.bal" <<'BAL'
class Account {
    private let balance = 100
}
let account = Account()
show(account.balance)
BAL
if "$BIN" "$BIN.private-read.bal" >"$BIN.private-read.out" 2>&1; then echo "Expected private property read to fail." >&2; exit 1; fi
grep -Fq "private property access denied" "$BIN.private-read.out"
cat > "$BIN.private-write.bal" <<'BAL'
class Account {
    private let balance = 100
}
let account = Account()
account.balance = 200
BAL
if "$BIN" "$BIN.private-write.bal" >"$BIN.private-write.out" 2>&1; then echo "Expected private property write to fail." >&2; exit 1; fi
grep -Fq "private property write denied" "$BIN.private-write.out"
cat > "$BIN.private-method.bal" <<'BAL'
class Account {
    private function secret() {
        show("hidden")
    }
}
let account = Account()
account.secret()
BAL
if "$BIN" "$BIN.private-method.bal" >"$BIN.private-method.out" 2>&1; then echo "Expected private method call to fail." >&2; exit 1; fi
grep -Fq "private method access denied" "$BIN.private-method.out"
rm -f "$BIN.access.bal" "$BIN.access.err" "$BIN.private-read.bal" "$BIN.private-read.out" "$BIN.private-write.bal" "$BIN.private-write.out" "$BIN.private-method.bal" "$BIN.private-method.out"
echo "BAL constructor, methods, and access modifier tests passed."
cat > "$BIN.static.bal" <<'BAL'
class Calculator {
    static let version = "1.0"
    static let total = 0
    static function add(a, b) {
        return a + b
    }
    static function remember(value) {
        Calculator.total = value
    }
    static function get_total() {
        return Calculator.total
    }
}
show(Calculator.version)
show(Calculator.add(10, 20))
Calculator.remember(75)
show(Calculator.get_total())
let calculator = Calculator()
BAL
static_out="$("$BIN" "$BIN.static.bal" 2>"$BIN.static.err" | tail -n +5)"
expected_static=$(printf '1.0\n30\n75')
[ "$static_out" = "$expected_static" ]
cat > "$BIN.static-private.bal" <<'BAL'
class Counter {
    private static let secret = 7
    private static function reveal() {
        return Counter.secret
    }
    static function value() {
        return Counter.reveal()
    }
}
show(Counter.value())
BAL
private_out="$("$BIN" "$BIN.static-private.bal" 2>"$BIN.static-private.err" | tail -n +5)"
[ "$private_out" = "7" ]
cat > "$BIN.static-private-denied.bal" <<'BAL'
class Counter {
    private static let secret = 7
}
show(Counter.secret)
BAL
if "$BIN" "$BIN.static-private-denied.bal" >"$BIN.static-private-denied.out" 2>&1; then echo "Expected private static property access to fail." >&2; exit 1; fi
grep -Fq "private static property access denied" "$BIN.static-private-denied.out"
cat > "$BIN.static-instance-error.bal" <<'BAL'
class Calculator {
    static function add(a, b) {
        return a + b
    }
}
let calculator = Calculator()
calculator.add(1, 2)
BAL
if "$BIN" "$BIN.static-instance-error.bal" >"$BIN.static-instance-error.out" 2>&1; then echo "Expected static method through instance to fail." >&2; exit 1; fi
grep -Fq "no instance method 'add'" "$BIN.static-instance-error.out"
rm -f "$BIN.static.bal" "$BIN.static.err" "$BIN.static-private.bal" "$BIN.static-private.err" "$BIN.static-private-denied.bal" "$BIN.static-private-denied.out" "$BIN.static-instance-error.bal" "$BIN.static-instance-error.out"
echo "BAL static methods and properties tests passed."

