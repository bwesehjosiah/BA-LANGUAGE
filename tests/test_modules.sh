#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
ROOT="$(pwd)"
BIN="${TMPDIR:-/tmp}/bal-modules-test"
WORK="$BIN-work"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
rm -rf "$WORK"
mkdir -p "$WORK"
cd "$ROOT"
out="$("$BIN" examples/modules/main.bal 2>"$BIN.err" | tail -n +5)"
printf '%s\n' "$out" | grep -qx "BAL Modules"
printf '%s\n' "$out" | grep -qx "81"
printf '%s\n' "$out" | grep -qx "42"
printf '%s\n' "$out" | grep -qx "Module import completed!"
cat > "$WORK/missing.bal" <<'BAL'
import "missing-module.bal"
BAL
if "$BIN" "$WORK/missing.bal" >"$BIN.out" 2>"$BIN.err"; then
    echo "Expected a missing module import to fail." >&2
    exit 1
fi
grep -q "could not import module" "$BIN.err"
cat > "$WORK/once.bal" <<'BAL'
function module_value() {
    return 7
}
BAL
cat > "$WORK/twice.bal" <<'BAL'
import "once.bal"
import "once.bal"
show(module_value())
BAL
(cd "$WORK" && "$BIN" twice.bal >"$BIN.twice" 2>"$BIN.twice.err")
tail -n 1 "$BIN.twice" | grep -qx "7"
echo "$out"
echo "BAL module tests passed."
