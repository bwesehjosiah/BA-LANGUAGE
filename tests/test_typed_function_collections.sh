#!/usr/bin/env sh
set -eu
CC=cc
TMP="$PREFIX/tmp/bal-typed-function-collections"
SRC="$PREFIX/tmp/bal-typed-function-collections.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
function get_scores(): array<number> { return [80, 90, 100] }
function sum_scores(scores: array<number>): number {
    return scores[0] + scores[1] + scores[2]
}
function make_matrix(): array<array<number>> => [[1, 2], [3, 4]]
function first_group(groups: map<string, array<number>>): array<number> {
    return get(groups, "first")
}
let scores = get_scores()
show(sum_scores(scores))
let matrix = make_matrix()
show(matrix)
let groups: map<string, array<number>> = map()
set(groups, "first", [5, 6])
let selected = first_group(groups)
selected.add(7)
show(groups)
BAL
out="$("$TMP" "$SRC" | tail -n +5)"
printf '%s\n' "$out" | grep -Fqx '270'
printf '%s\n' "$out" | grep -Fqx '[[1, 2], [3, 4]]'
printf '%s\n' "$out" | grep -Fqx '{first: [5, 6, 7]}'
cat > "$SRC" <<'BAL'
function total(values: array<number>): number { return 1 }
show(0)
show(total(["wrong"]))
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid typed collection parameter unexpectedly succeeded' >&2; exit 1; fi
grep -q 'parameter 1 of function requires array<number>' "$SRC.out"
cat > "$SRC" <<'BAL'
function values(): array<number> { return ["wrong"] }
show(0)
show(values())
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid typed collection return unexpectedly succeeded' >&2; exit 1; fi
grep -q 'function return requires array<number>' "$SRC.out"
cat > "$SRC" <<'BAL'
function update(values: array<array<number>>): array<array<number>> {
    let row = values[0]
    row.add(9)
    return values
}
let matrix = update([[1, 2]])
show(matrix)
BAL
out="$("$TMP" "$SRC" | tail -n +5)"
printf '%s\n' "$out" | grep -Fqx '[[1, 2, 9]]'
cat > "$SRC" <<'BAL'
function update(values: array<array<number>>): array<array<number>> {
    let row = values[0]
    row.add("bad")
    return values
}
show(0)
update([[1]])
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'nested typed parameter mutation unexpectedly succeeded' >&2; exit 1; fi
grep -q 'typed array requires number elements' "$SRC.out"
cat > "$SRC" <<'BAL'
class Store {
    function keep(values: array<number>): array<number> { return values }
}
let store = Store()
let result = store.keep([1, 2])
show(result)
BAL
out="$("$TMP" "$SRC" | tail -n +5)"
printf '%s\n' "$out" | grep -Fqx '[1, 2]'
cat > "$SRC" <<'BAL'
class Store {
    function keep(values: array<number>): array<number> { return values }
}
let store = Store()
show(0)
store.keep(["bad"])
BAL
if "$TMP" "$SRC" >"$SRC.out" 2>&1; then echo 'invalid typed method collection parameter unexpectedly succeeded' >&2; exit 1; fi
grep -q "parameter 1 of method 'keep' requires array<number>" "$SRC.out"
echo 'BAL typed function collection tests passed.'
