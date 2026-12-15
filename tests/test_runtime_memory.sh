#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-runtime-memory-test"
SRC="${TMPDIR:-/tmp}/bal-runtime-memory-stress.bal"

"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
cat > "$SRC" <<'BAL'
class Box {
    let value = 0
}

for i in 1..500 {
    let values = [i, i + 1, i + 2]
    let data = map()
    set(data, "value", values[0])
    let box = Box()
    box.value = get(data, "value")
}
show("Runtime allocation stress completed")
BAL

out="$("$TMP" "$SRC" 2>"$TMP.err")"
printf '%s\n' "$out" | grep -qx "Runtime allocation stress completed"
test ! -s "$TMP.err"
echo "BAL runtime memory stress tests passed."
