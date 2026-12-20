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
let direction = "north"
switch direction {
    case "south":
        show("wrong direction")
    case "north":
        show("switch matched")
        break
    default:
        show("wrong default")
}
let i = 0
while i < 3 {
    i = i + 1
    switch i {
        case 1:
            continue
        case 2:
            show("continue through switch")
            break
        default:
            show("loop default")
    }
}
switch 99 {
    case 1:
        show("wrong unmatched case")
    default:
        show("switch default")
}
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'From function: bytecode VM'
printf '%s\n' "$out" | grep -qx '42'
printf '%s\n' "$out" | grep -Fqx '[1, 2, 3]'
printf '%s\n' "$out" | grep -qx 'switch matched'
printf '%s\n' "$out" | grep -qx 'continue through switch'
printf '%s\n' "$out" | grep -qx 'switch default'
if printf '%s\n' "$out" | grep -Eq 'wrong direction|wrong default|wrong unmatched case'; then
    echo 'bytecode switch selected an incorrect branch' >&2
    exit 1
fi
# File I/O is outside the VM subset and must continue to work through AST fallback.
out="$("$TMP" examples/file_handling.bal)"
printf '%s\n' "$out" | grep -Fq 'File handling completed!'
echo 'BAL CLI bytecode-first execution and AST fallback tests passed.'
