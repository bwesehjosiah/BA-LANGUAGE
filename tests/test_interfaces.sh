#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
BIN="${TMPDIR:-/tmp}/bal-interfaces-test"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
out="$("$BIN" examples/interfaces_abstract.bal 2>"$BIN.err" | tail -n +5)"
expected=$(cat <<'OUT'
Drawing circle
25
OUT
)
[ "$out" = "$expected" ]
cat > "$BIN.missing-interface.bal" <<'BAL'
interface Printable {
    function print()
}
class Report implements Printable {
}
BAL
if "$BIN" "$BIN.missing-interface.bal" >"$BIN.missing-interface.out" 2>&1; then echo "Expected interface validation to fail." >&2; exit 1; fi
grep -Fq "does not implement interface method 'print'" "$BIN.missing-interface.out"
cat > "$BIN.abstract.bal" <<'BAL'
abstract class Shape {
    abstract function area()
}
class Square extends Shape {
    function area() {
        return 25
    }
}
let shape = Square()
show(shape.area())
BAL
abstract_out="$("$BIN" "$BIN.abstract.bal" 2>"$BIN.abstract.err" | tail -n +5)"
[ "$abstract_out" = "25" ]
cat > "$BIN.abstract-instantiation.bal" <<'BAL'
abstract class Shape {
    abstract function area()
}
let shape = Shape()
BAL
if "$BIN" "$BIN.abstract-instantiation.bal" >"$BIN.abstract-instantiation.out" 2>&1; then echo "Expected abstract class instantiation to fail." >&2; exit 1; fi
grep -Fq "cannot instantiate abstract class 'Shape'" "$BIN.abstract-instantiation.out"
cat > "$BIN.unimplemented-abstract.bal" <<'BAL'
abstract class Shape {
    abstract function area()
}
class EmptyShape extends Shape {
}
BAL
if "$BIN" "$BIN.unimplemented-abstract.bal" >"$BIN.unimplemented-abstract.out" 2>&1; then echo "Expected abstract method validation to fail." >&2; exit 1; fi
grep -Fq "does not implement abstract method 'area'" "$BIN.unimplemented-abstract.out"
echo "BAL interfaces and abstract class tests passed."
