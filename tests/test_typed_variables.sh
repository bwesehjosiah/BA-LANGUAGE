#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-typed-variables"
SRC="${TMPDIR:-/tmp}/bal-typed-variables.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
enum Direction {
    NORTH
    SOUTH
}
let age: number = 21
let name: string = "Josiah"
let scores: array = [10, 20]
let settings: map = map()
class Person {
    let age = 20
}
let profile: object = Person()
let typed_profile: Person = Person()
let heading: Direction = Direction.NORTH
let callback: function = remember count = 0 { count = count + 1 }
show(age)
show(name)
show(type_of(scores))
show(type_of(settings))
show(type_of(profile))
show(type_of(typed_profile))
show(heading)
show(type_of(callback))
age = 22
show(age)
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx '21'
printf '%s\n' "$out" | grep -qx 'Josiah'
printf '%s\n' "$out" | grep -qx 'array'
printf '%s\n' "$out" | grep -qx 'map'
[ "$(printf '%s\n' "$out" | grep -cx 'object')" -eq 2 ]
printf '%s\n' "$out" | grep -qx 'Direction.NORTH'
printf '%s\n' "$out" | grep -qx 'function'
printf '%s\n' "$out" | grep -qx '22'
cat > "$SRC" <<'BAL'
let age: number = "twenty"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed initializer mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "requires number" "$SRC.out"
cat > "$SRC" <<'BAL'
let age: number = 21
age = "old"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed reassignment mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "requires number, received string" "$SRC.out"
cat > "$SRC" <<'BAL'
enum Direction { 
    NORTH
}
let heading: Direction = Direction.NORTH
heading = "NORTH"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'enum type mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "requires Direction, received string" "$SRC.out"
echo 'BAL typed variable tests passed.'
