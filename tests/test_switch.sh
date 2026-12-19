#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-switch-test"
mkdir -p "$(dirname "$TMP")"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP"
out=$("$TMP" examples/switch.bal | tail -n +5)
expected=$(printf 'Excellent\nMoving north\nNorth selected\n1\nswitch break\n3\n1\nloop break\n3\n4\n1\n3\n4\n5')
[ "$out" = "$expected" ] || { printf 'Unexpected switch output:\n%s\n' "$out" >&2; exit 1; }

extra="${TMP}.nested.bal"
cat > "$extra" <<'BAL'
function stop_loop() {
    while 1 {
        break
    }
    return 7
}
switch stop_loop() {
    case 7:
        show("function selector")
        switch 2 {
            case 2:
                show("nested switch")
                break
            default:
                show("wrong nested")
        }
        show("outer switch continues")
    default:
        show("wrong selector")
}
let n = 0
while n < 2 {
    n = n + 1
    show(stop_loop())
}
switch 99 {
    case 1:
        show("wrong unmatched case")
}
show("no-match completed")
BAL
extra_out=$("$TMP" "$extra" | tail -n +5)
extra_expected=$(printf 'function selector\nnested switch\nouter switch continues\n7\n7\nno-match completed')
[ "$extra_out" = "$extra_expected" ] || { printf 'Unexpected nested-control output:\n%s\n' "$extra_out" >&2; exit 1; }

extra="${TMP}.loop-inside-switch.bal"
cat > "$extra" <<'BAL'
switch 1 {
    case 1:
        let n = 0
        while n < 3 {
            n = n + 1
            if n == 2 {
                break
            }
            show(n)
        }
        show("after loop")
    default:
        show("wrong")
}
show("after switch")
BAL
extra_out=$("$TMP" "$extra" | tail -n +5)
extra_expected=$(printf '1\nafter loop\nafter switch')
[ "$extra_out" = "$extra_expected" ] || { printf 'Unexpected nested-control output:\n%s\n' "$extra_out" >&2; exit 1; }

cat > "$extra" <<'BAL'
switch 1 {
    case 1:
        let n = 0
        while n < 3 {
            n = n + 1
            if n == 2 {
                break
            }
            show(n)
        }
        show("after loop")
    default:
        show("wrong")
}
show("after switch")
BAL
extra_out=$("$TMP" "$extra" | tail -n +5)
extra_expected=$(printf '1\nafter loop\nafter switch')
[ "$extra_out" = "$extra_expected" ] || { printf 'Unexpected loop-inside-switch output:\n%s\n' "$extra_out" >&2; exit 1; }

invalid="${TMP}.duplicate-default.bal"
cat > "$invalid" <<'BAL'
switch 1 {
    default:
        show("first")
    default:
        show("second")
}
BAL
if "$TMP" "$invalid" >/dev/null 2>&1; then
    echo 'duplicate default was incorrectly accepted' >&2
    exit 1
fi

invalid="${TMP}.break-outside.bal"
printf 'break\n' > "$invalid"
if "$TMP" "$invalid" >/dev/null 2>&1; then
    echo 'break outside loop/switch was incorrectly accepted' >&2
    exit 1
fi

printf '%s\n' "$out"
echo 'BAL switch/case/default tests passed.'
