#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
TMP="${TMPDIR:-/tmp}/bal-bytecode-compiler-test"
"$CC" -std=c11 -Wall -Wextra -Werror -Wno-error=misleading-indentation -Icompiler \
    compiler/lexer.c compiler/parser.c compiler/bytecode.c \
    compiler/bytecode_compiler.c tests/test_bytecode_compiler.c -lm -o "$TMP"
"$TMP"
