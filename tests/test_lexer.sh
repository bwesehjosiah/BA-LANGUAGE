#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
"$CC" -std=c11 -Wall -Wextra tests/test_lexer.c compiler/lexer.c -o ${TMPDIR:-/tmp}/bal-lexer-test
${TMPDIR:-/tmp}/bal-lexer-test
echo "BAL lexer tests passed."
