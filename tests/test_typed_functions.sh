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
show(add("wrong"))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed parameter mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "parameter 'a'.*requires number" "$SRC.out"
cat > "$SRC" <<'BAL'
function add(a: number): number { return "wrong" }
show(add(1))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed return mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "function 'add' must return number" "$SRC.out"
cat > "$SRC" <<'BAL'
function choose(value: string): number => value
show(choose("wrong"))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed arrow return mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "must return number" "$SRC.out"
cat > "$SRC" <<'BAL'
class Calculator {
    function add(a: number): number { return a }
}
let calc = Calculator()
show(calc.add("wrong"))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed method parameter mismatch unexpectedly succeeded' >&2; exit 1; fi
grep -q "parameter 'a'.*requires number" "$SRC.out"
echo 'BAL typed function tests passed.'
