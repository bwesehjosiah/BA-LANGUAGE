#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
ROOT="$(pwd)"
BIN="${TMPDIR:-/tmp}/bal-maps-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
out="$("$BIN" examples/dictionaries.bal 2>"$BIN.err" | tail -n +5)"
printf '%s\n' "$out" | grep -qx "BAL Dictionaries and Maps"
printf '%s\n' "$out" | grep -qx "Josiah"
printf '%s\n' "$out" | grep -qx "20"
printf '%s\n' "$out" | grep -qx "1"
printf '%s\n' "$out" | grep -qx "0"
printf '%s\n' "$out" | grep -qx "3"
printf '%s\n' "$out" | grep -Fqx "[name, age, language]"
printf '%s\n' "$out" | grep -qx "21"
printf '%s\n' "$out" | grep -qx "{name: Josiah, age: 21, language: BAL}"
printf '%s\n' "$out" | grep -qx "Dictionary operations completed!"
cat > "${TMPDIR:-/tmp}/bal-map-invalid.bal" <<'BAL'
let data = map()
get(data, "missing")
BAL
if "$BIN" "${TMPDIR:-/tmp}/bal-map-invalid.bal" >"$BIN.out" 2>"$BIN.err"; then
    echo "Expected missing map key lookup to fail." >&2
    exit 1
fi
grep -q "get() key 'missing' does not exist" "$BIN.err"
printf '%s\n' "$out"
echo "BAL dictionary and map tests passed."
