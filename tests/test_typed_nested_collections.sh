#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-typed-nested"
SRC="${TMPDIR:-/tmp}/bal-typed-nested.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
let matrix: array<array<number>> = [[1, 2], [3, 4]]
let inner = matrix[0]
inner.add(5)
show(matrix)
let groups: map<string, array<number>> = map()
set(groups, "first", [7, 8])
show(groups)
BAL
out="$("$TMP" "$SRC" | tail -n +5)"
printf '%s\n' "$out" | grep -Fqx '[[1, 2, 5], [3, 4]]'
printf '%s\n' "$out" | grep -Fqx '{first: [7, 8]}'
cat > "$SRC" <<'BAL'
let matrix: array<array<number>> = [[1, "bad"]]
show(matrix)
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid nested initializer unexpectedly succeeded' >&2; exit 1; fi
grep -q 'requires array<array<number>>' "$SRC.out"
cat > "$SRC" <<'BAL'
let matrix: array<array<number>> = [[1]]
show(0)
let inner = matrix[0]
inner.add("bad")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid nested append unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
cat > "$SRC" <<'BAL'
let matrix: array<array<number>> = [[1]]
show(0)
let inner = matrix[0]
inner[0] = "bad"
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid nested index assignment unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
cat > "$SRC" <<'BAL'
let groups: map<string, array<number>> = map()
show(0)
set(groups, "first", [1])
let inner = get(groups, "first")
inner.add("bad")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid nested map value mutation unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
cat > "$SRC" <<'BAL'
let records: array<map<string, number>> = [map()]
let record = records[0]
show(0)
set(record, "age", "bad")
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'nested map value mutation unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed map requires number values' "$SRC.out"
cat > "$SRC" <<'BAL'
let bad: array<map<string, number>> = [map()]
show(bad)
BAL
"$TMP" "$SRC" >/dev/null
echo 'BAL typed nested collection tests passed.'
