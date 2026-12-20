#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-typed-variables-vm"
SRC="${TMPDIR:-/tmp}/bal-typed-variables-vm.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
let age: number = 21
let name: string = "BAL"
let values: array = [1, 2, 3]
let settings: map = map()
enum Direction {
    NORTH
    SOUTH
}
let heading: Direction = Direction.NORTH
show(age)
show(name)
show(values)
show(type_of(settings))
show(heading)
age = 22
show(age)
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx '21'
printf '%s\n' "$out" | grep -qx 'BAL'
printf '%s\n' "$out" | grep -Fqx '[1, 2, 3]'
printf '%s\n' "$out" | grep -qx 'map'
printf '%s\n' "$out" | grep -qx 'Direction.NORTH'
printf '%s\n' "$out" | grep -qx '22'
cat > "$SRC" <<'BAL'
let age: number = 21
show(age)
age = "old"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed VM reassignment mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q 'BAL VM Runtime Error: type error: value requires number, received string' "$SRC.out"
cat > "$SRC" <<'BAL'
show(0)
let age: number = "wrong"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed VM initializer mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q 'BAL VM Runtime Error: type error: value requires number, received string' "$SRC.out"
cat > "$SRC" <<'BAL'
function update() {
    let score: number = 8
    show(score)
    score = "bad"
    return score
}
show(update())
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed function-local mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q 'BAL VM Runtime Error: type error: value requires number, received string' "$SRC.out"
echo 'BAL typed variable bytecode VM tests passed.'
