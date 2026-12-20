#!/usr/bin/env sh
set -eu

CC="${CC:-cc}"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o ${TMPDIR:-/tmp}/bal-test

output="$(${TMPDIR:-/tmp}/bal-test examples/functions.bal)"
printf '%s\n' "$output"

printf '%s\n' "$output" | grep -qx '19'
printf '%s\n' "$output" | grep -qx '30'

cat > "${TMPDIR:-/tmp}/bal-arrow-functions.bal" <<'BAL'
function square(number) => number * number
function add(a, b) => a + b
show(square(5))
show(add(10, 7))
BAL
arrow_output="$("${TMPDIR:-/tmp}/bal-test" "${TMPDIR:-/tmp}/bal-arrow-functions.bal")"
printf '%s\n' "$arrow_output" | grep -qx '25'
printf '%s\n' "$arrow_output" | grep -qx '17'

echo "BAL function tests passed (including arrow functions)."
