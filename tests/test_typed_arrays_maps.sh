#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-typed-arrays-maps"
SRC="${TMPDIR:-/tmp}/bal-typed-arrays-maps.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
let scores: array<number> = [80, 90, 100]
scores.add(110)
scores[0] = 75
show(scores)
let ages: map<string, number> = map()
set(ages, "Josiah", 21)
show(get(ages, "Josiah"))
BAL
out="$("$TMP" "$SRC" | tail -n +5)"
printf '%s\n' "$out" | grep -Fqx '[75, 90, 100, 110]'
printf '%s\n' "$out" | grep -Fqx '21'
cat > "$SRC" <<'BAL'
let scores: array<number> = [1, "bad"]
show(scores)
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid typed array initializer unexpectedly succeeded' >&2; exit 1; fi
grep -q 'requires array<number>' "$SRC.out"
cat > "$SRC" <<'BAL'
let scores: array<number> = [1]
show(0)
scores.add("bad")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid typed array append unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
cat > "$SRC" <<'BAL'
let scores: array<number> = [1]
show(0)
scores[0] = "bad"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid typed array replacement unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
cat > "$SRC" <<'BAL'
let ages: map<string, number> = map()
show(0)
set(ages, "Josiah", "twenty-one")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid typed map value unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed map requires number values' "$SRC.out"
cat > "$SRC" <<'BAL'
let ages: map<string, number> = map()
show(0)
set(ages, "Josiah", 21)
set(ages, "Andy", "bad")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid second typed map value unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed map requires number values' "$SRC.out"
cat > "$SRC" <<'BAL'
let scores: array<number> = [1]
let alias = scores
show(0)
alias.add("bad")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'typed array alias bypassed element checks' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
echo 'BAL typed array and map tests passed.'
