#!/usr/bin/env sh
set -eu
CC="${CC:-clang}"
TMP="${TMPDIR:-/tmp}/bal-runtime-gc-test"
"$CC" -std=c11 -Wall -Wextra -Werror -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    tests/test_runtime_gc.c -o "$TMP"
"$TMP" > "$TMP.out"
grep -qx '88' "$TMP.out"
grep -qx '55' "$TMP.out"
grep -qx '123' "$TMP.out"
grep -qx '6' "$TMP.out"
grep -qx '1200' "$TMP.out"
grep -qx '1400' "$TMP.out"
grep -qx '20' "$TMP.out"
grep -qx '33' "$TMP.out"
grep -qx '77' "$TMP.out"
grep -qx '10' "$TMP.out"
grep -qx '1' "$TMP.out"
grep -qx '1' "$TMP.out"
grep -qx 'BAL runtime garbage collection test passed.' "$TMP.out"
echo "BAL runtime garbage collection sanitizer tests passed."
