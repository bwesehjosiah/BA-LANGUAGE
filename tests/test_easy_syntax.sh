#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}"
"$CC" -std=c11 -Wall -Wextra compiler/main.c -o "$TMP/bal-easy-syntax-test"
cat > "$TMP/bal-easy-syntax-test.bal" <<'BAL'
name = "Josiah"
age = 21
show(name)
show(age)
repeat 3 {
    show("repeat works")
}
numbers = [10, 20, 30]
numbers.add(40)
numbers.remove(20)
show(numbers)
words = ["red", "green", "blue"]
words.remove("green")
words.add("gold")
show(words)
counter = remember count = 0 {
    count = count + 1
    return count
}
show(counter())
show(counter())
show(counter())
BAL
output="$("$TMP/bal-easy-syntax-test" "$TMP/bal-easy-syntax-test.bal")"
printf '%s\n' "$output"
printf '%s\n' "$output" | grep -qx 'Josiah'
printf '%s\n' "$output" | grep -qx '21'
printf '%s\n' "$output" | grep -xc 'repeat works' | grep -qx '3'
printf '%s\n' "$output" | grep -Fqx '[10, 30, 40]'
printf '%s\n' "$output" | grep -Fqx '[red, blue, gold]'
printf '%s\n' "$output" | grep -qx '1'
printf '%s\n' "$output" | grep -qx '2'
printf '%s\n' "$output" | grep -qx '3'
echo "BAL easy syntax tests passed."
