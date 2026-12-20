#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-multi-generic"
SRC="${TMPDIR:-/tmp}/bal-multi-generic.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
function pair<T, U>(first: T, second: U): array<T> { return [first] }
function choose<T, U>(first: T, second: U): U { return second }
function mixed<T, U>(left: array<T>, right: array<U>): array<U> { return right }
function nested<T, U>(left: array<array<T>>, right: array<U>): array<U> { return right }
function eight<A, B, C, D, E, F, G, H>(a: A, b: B, c: C, d: D, e: E, f: F, g: G, h: H): H { return h }
show(pair(10, "ten"))
show(choose("name", 42))
show(mixed([1, 2], ["a", "b"]))
show(nested([[1, 2]], ["x", "y"]))
show(eight(1, "b", 2, "d", 3, "f", 4, "last"))
class PairBox {
 function select<T, U>(first: T, second: U): U { return second }
 static function static_select<T, U>(first: T, second: U): U { return second }
}
let box = PairBox()
show(box.select("x", 9))
show(PairBox.static_select("static", 10))
function map_value<K, V>(items: map<K, V>, key: K): V { return get(items, key) }
function map_identity<K, V>(items: map<K, V>): map<K, V> { return items }
let numbers = map()
set(numbers, "answer", 42)
show(map_value(numbers, "answer"))
let texts = map()
set(texts, "name", "BAL")
let copied_texts = map_identity(texts)
show(map_value(copied_texts, "name"))
function explicit_empty<T>(): array<T> { return [] }
function explicit_map<K, V>(): map<K, V> { return map() }
function explicit_choose<T, U>(left: T, right: U): U { return right }
let empty_numbers = explicit_empty<number>()
empty_numbers.add(7)
show(empty_numbers)
let explicit_names = explicit_map<string, string>()
set(explicit_names, "language", "BAL")
show(explicit_names)
show(explicit_choose<string, number>("answer", 42))
show(3 < 4)
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -Fqx '[10]'
printf '%s\n' "$out" | grep -qx '42'
printf '%s\n' "$out" | grep -Fqx '[a, b]'
printf '%s\n' "$out" | grep -Fqx '[x, y]'
printf '%s\n' "$out" | grep -qx 'last'
printf '%s\n' "$out" | grep -qx '9'
printf '%s\n' "$out" | grep -qx '10'
printf '%s\n' "$out" | grep -qx '42'
printf '%s\n' "$out" | grep -qx 'BAL'
printf '%s\n' "$out" | grep -Fqx '[7]'
printf '%s\n' "$out" | grep -Fqx '{language: BAL}'
printf '%s\n' "$out" | grep -qx '1'
cat > "$SRC" <<'BAL'
function pair<T, U>(first: T, second: U): array<T> { return [second] }
show(0)
pair(10, "wrong")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'generic return mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q 'function return requires array<number>' "$SRC.out"
cat > "$SRC" <<'BAL'
function same<T, U>(first: T, second: T): U { return second }
show(0)
same(1, "x")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'repeated generic mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q 'parameter 2 of function' "$SRC.out"
cat > "$SRC" <<'BAL'
function duplicate<T, T>(first: T): T { return first }
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'duplicate generic declaration unexpectedly succeeded' >&2; exit 1; fi
grep -q 'duplicate generic type parameter' "$SRC.out"
echo 'BAL multiple generic function tests passed.'

cat > "$SRC" <<'BAL'
function too_many<A, B, C, D, E, F, G, H, I>(a: A): A { return a }
show(too_many(1))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'more than eight generic parameters unexpectedly succeeded' >&2; exit 1; fi
grep -q 'maximum 8' "$SRC.out"

cat > "$SRC" <<'BAL'
function map_value<K, V>(items: map<K, V>, key: K): V { return get(items, key) }
let values = map()
set(values, "answer", 42)
show(0)
map_value(values, "answer")
set(values, "wrong", "text")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'generic map value mutation unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed map requires number values' "$SRC.out"
echo 'BAL generic map inference tests passed.'

cat > "$SRC" <<'BAL'
function explicit_identity<T>(value: T): T { return value }
show(0)
explicit_identity<number>("wrong")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'explicit generic type mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q 'parameter 1 of function requires number' "$SRC.out"
