#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-typed-functions"
SRC="${TMPDIR:-/tmp}/bal-typed-functions.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
function add(a: number, b: number): number {
    return a + b
}
function echo_text(value: string): string => value
show(add(2, 3))
show(echo_text("BAL"))
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx '5'
printf '%s\n' "$out" | grep -qx 'BAL'
cat > "$SRC" <<'BAL'
function add(a: number): number { return a }
show(0)
show(add("wrong"))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed parameter mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -Eq "BAL VM Runtime Error: type error: parameter 1 of function requires number|parameter 'a'.*requires number" "$SRC.out"
cat > "$SRC" <<'BAL'
function add(a: number): number { return "wrong" }
show(0)
show(add(1))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed return mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -Eq "BAL VM Runtime Error: type error: function return requires number|function 'add' must return number" "$SRC.out"
cat > "$SRC" <<'BAL'
function choose(value: string): number => value
show(0)
show(choose("wrong"))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed arrow return mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -Eq "type error: function return requires number|must return number" "$SRC.out"
cat > "$SRC" <<'BAL'
class Calculator {
    function add(a: number): number { return a }
}
let calc = Calculator()
show(0)
show(calc.add("wrong"))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed method parameter mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "type error: parameter 1 of method 'add' requires number" "$SRC.out"

cat > "$SRC" <<'BAL'
function missing(value: number): number { show(value) }
show(0)
show(missing(3))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed function missing return unexpectedly succeeded' >&2; exit 1; fi
grep -q "did not return a value" "$SRC.out"

cat > "$SRC" <<'BAL'
enum Direction {
    NORTH
    SOUTH
}
function keep_direction(value: Direction): Direction => value
show(keep_direction(Direction.NORTH))
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'Direction.NORTH'
cat > "$SRC" <<'BAL'
enum Direction {
    NORTH
    SOUTH
}
function keep_direction(value: Direction): Direction => value
show(0)
show(keep_direction("NORTH"))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed enum parameter mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "parameter 1 of function requires Direction" "$SRC.out"

echo "BAL typed function tests passed."
