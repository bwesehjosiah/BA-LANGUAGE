#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-cli-bytecode-test"
SRC="${TMPDIR:-/tmp}/bal-cli-bytecode-test.bal"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
function announce(value) {
    show("From function: " + value)
    return 40 + 2
}
let answer = announce("bytecode VM")
show(answer)
show([1, 2, 3])
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'From function: bytecode VM'
printf '%s\n' "$out" | grep -qx '42'
printf '%s\n' "$out" | grep -Fqx '[1, 2, 3]'
# File I/O is outside the VM subset and must continue to work through AST fallback.
out="$("$TMP" examples/file_handling.bal)"
printf '%s\n' "$out" | grep -Fq 'File handling completed!'
echo 'BAL CLI bytecode-first execution and AST fallback tests passed.'
