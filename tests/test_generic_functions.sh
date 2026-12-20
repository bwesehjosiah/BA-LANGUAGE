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
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'Josiah'
printf '%s\n' "$out" | grep -qx '42'
printf '%s\n' "$out" | grep -qx '80'
printf '%s\n' "$out" | grep -Fqx '[BAL]'
printf '%s\n' "$out" | grep -Fqx '[1, 2]'
cat > "$SRC" <<'BAL'
function keep<T>(value: T): T { return value }
show(keep("text"))
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'text'
echo 'BAL generic function tests passed.'
