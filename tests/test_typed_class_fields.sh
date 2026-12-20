#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-typed-class-fields"
SRC="${TMPDIR:-/tmp}/bal-typed-class-fields.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
class Parent {
    let count: number = 1
}
class Child extends Parent {
    let label: string = "child"
}
let item = Child()
item.count = 5
item.label = "BAL"
show(item.count)
show(item.label)
BAL
out="$("$TMP" "$SRC" | tail -n +5)"
printf '%s\n' "$out" | grep -qx '5'
printf '%s\n' "$out" | grep -qx 'BAL'
cat > "$SRC" <<'BAL'
class Account { let balance: number = 10 }
let account = Account()
show(0)
account.balance = "ten"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid instance field assignment unexpectedly succeeded' >&2; exit 1; fi
grep -q "field 'balance' requires number" "$SRC.out"
cat > "$SRC" <<'BAL'
class Config { static let version: string = "1.0" }
show(0)
Config.version = 10
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid static field assignment unexpectedly succeeded' >&2; exit 1; fi
grep -q "field 'version' requires string" "$SRC.out"
cat > "$SRC" <<'BAL'
class Account { let balance: number = 10 }
class Savings extends Account { let rate: number = 2 }
let account = Savings()
show(0)
account.balance = "bad"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid inherited field assignment unexpectedly succeeded' >&2; exit 1; fi
grep -q "field 'balance' requires number" "$SRC.out"
echo "BAL typed class field tests passed."
