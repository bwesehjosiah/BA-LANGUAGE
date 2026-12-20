#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-generic-functions"
SRC="${TMPDIR:-/tmp}/bal-generic-functions.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
function identity<T>(value: T): T { return value }
function first<T>(items: array<T>): T { return items[0] }
function wrap<T>(value: T): array<T> { return [value] }
function nested<T>(items: array<array<T>>): array<T> { return items[0] }
show(identity("Josiah"))
show(identity(42))
show(first([80, 90, 100]))
show(wrap("BAL"))
show(nested([[1, 2], [3, 4]]))
function same<T>(left: T, right: T): T { return right }
show(same(7, 8))
class Holder { function keep<T>(value: T): T { return value } }
let holder = Holder()
show(holder.keep(11))
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'Josiah'
printf '%s\n' "$out" | grep -qx '42'
printf '%s\n' "$out" | grep -qx '80'
printf '%s\n' "$out" | grep -Fqx '[BAL]'
printf '%s\n' "$out" | grep -Fqx '[1, 2]'
printf '%s\n' "$out" | grep -qx '8'
printf '%s\n' "$out" | grep -qx '11'
cat > "$SRC" <<'BAL'
function keep<T>(value: T): T { return value }
show(keep("text"))
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'text'
cat > "$SRC" <<'BAL'
function same<T>(left: T, right: T): T { return right }
show(0)
same(7, "wrong")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'generic arguments with different types unexpectedly succeeded' >&2; exit 1; fi
grep -q 'parameter 2 of function requires number' "$SRC.out"
cat > "$SRC" <<'BAL'
function invalid<T>(value: T): T { return "wrong" }
show(0)
invalid(7)
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'generic return type mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q 'function return requires number' "$SRC.out"
cat > "$SRC" <<'BAL'
function add_bad<T>(items: array<T>): array<T> {
    items.add("wrong")
    return items
}
show(0)
add_bad([1, 2])
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'generic collection mutation unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
echo 'BAL generic function tests passed.'
