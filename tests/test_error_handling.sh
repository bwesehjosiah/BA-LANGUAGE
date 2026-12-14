#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
ROOT="$(pwd)"
BIN="${TMPDIR:-/tmp}/bal-error-handling-test"
WORK="$BIN-work"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
rm -rf "$WORK"
mkdir -p "$WORK"
cd "$WORK"
out="$("$BIN" "$ROOT/examples/error_handling.bal" 2>/dev/null | tail -n +5)"
printf '%s\n' "$out" | grep -q "to_number() received invalid numeric text"
printf '%s\n' "$out" | grep -q "File error caught"
printf '%s\n' "$out" | grep -q "read_file() could not open"
printf '%s\n' "$out" | grep -q "Execution continues after caught errors"
cat > "$WORK/uncaught.bal" <<'BAL'
let amount = to_number("invalid")
BAL
if "$BIN" "$WORK/uncaught.bal" >"$BIN.out" 2>"$BIN.err"; then
    echo "Expected an uncaught runtime error to fail." >&2
    exit 1
fi
grep -q "to_number() received invalid numeric text" "$BIN.err"
cat > "$WORK/nested.bal" <<'BAL'
try {
    try {
        let value = to_number("bad")
    } catch inner {
        show("Inner catch worked")
    }
    let value = to_number("also-bad")
} catch outer {
    show("Outer catch worked")
}
BAL
nested="$("$BIN" "$WORK/nested.bal" 2>/dev/null | tail -n +5)"
printf '%s\n' "$nested" | grep -q "Inner catch worked"
printf '%s\n' "$nested" | grep -q "Outer catch worked"
printf '%s\n' "$out"
echo "BAL error handling tests passed."
