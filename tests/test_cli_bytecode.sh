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
# Enum values retain their enum identity in the bytecode VM.
cat > "$SRC" <<'BAL'
enum Direction {
    NORTH
    SOUTH
    EAST
    WEST
}
enum Status {
    ACTIVE
    INACTIVE
}
let heading = Direction.NORTH
show(heading)
show(heading == Direction.NORTH)
show(heading == Direction.SOUTH)
show(heading == Status.ACTIVE)
show([Direction.NORTH, Direction.SOUTH])
function get_direction() { return Direction.WEST }
show(get_direction())
switch heading {
    case Direction.NORTH:
        show("enum switch matched")
    default:
        show("wrong enum switch")
}
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'Direction.NORTH'
printf '%s\n' "$out" | grep -qx '1'
printf '%s\n' "$out" | grep -qx '0'
printf '%s\n' "$out" | grep -Fqx '[Direction.NORTH, Direction.SOUTH]'
printf '%s\n' "$out" | grep -qx 'Direction.WEST'
printf '%s\n' "$out" | grep -qx 'enum switch matched'
if printf '%s\n' "$out" | grep -qx 'wrong enum switch'; then
    echo 'bytecode enum switch selected an incorrect branch' >&2
    exit 1
fi
# type_of() reports stable runtime categories, including enums.
cat > "$SRC" <<'BAL'
enum Direction {
    NORTH
    SOUTH
}
show(type_of(12))
show(type_of("hello"))
show(type_of([1, 2]))
show(type_of(map()))
show(type_of(object()))
show(type_of(Direction.NORTH))
show(type_of(remember count = 0 { count = count + 1 }))
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'number'
printf '%s\n' "$out" | grep -qx 'string'
printf '%s\n' "$out" | grep -qx 'array'
printf '%s\n' "$out" | grep -qx 'map'
printf '%s\n' "$out" | grep -qx 'object'
printf '%s\n' "$out" | grep -qx 'enum'
printf '%s\n' "$out" | grep -qx 'function'
# Unsupported file I/O forces AST fallback; type_of() must agree there too.
cat > "$SRC" <<'BAL'
enum Direction {
    NORTH
}
show(type_of(Direction.NORTH))
show(file_exists("README.md"))
BAL
out="$("$TMP" "$SRC")"
printf '%s\n' "$out" | grep -qx 'enum'
# File I/O is outside the VM subset and must continue to work through AST fallback.
out="$("$TMP" examples/file_handling.bal)"
printf '%s\n' "$out" | grep -Fq 'File handling completed!'
echo 'BAL CLI bytecode-first execution and AST fallback tests passed.'
