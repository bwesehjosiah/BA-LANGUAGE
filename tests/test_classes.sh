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
