#!/usr/bin/env sh
set -eu
CC="${CC:-clang}"
TMP="${TMPDIR:-/tmp}/bal-runtime-lifecycle-test"

"$CC" -std=c11 -Wall -Wextra -Werror -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    tests/test_runtime_lifecycle.c -o "$TMP"

"$TMP" > "$TMP.out"
lines=$(wc -l < "$TMP.out" | tr -d ' ')
test "$lines" = 40
test "$(sort -u "$TMP.out")" = "42"
echo "BAL runtime lifecycle sanitizer tests passed (40 sessions)."
