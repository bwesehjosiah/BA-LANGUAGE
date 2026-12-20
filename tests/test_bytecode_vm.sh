#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-bytecode-vm-test"
"$CC" -std=c11 -Wall -Wextra -Werror compiler/bytecode.c tests/test_bytecode_vm.c -lm -o "$TMP"
"$TMP"
