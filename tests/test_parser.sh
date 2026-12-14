#!/usr/bin/env sh
set -eu
CC="${CC:-cc}"
"$CC" -std=c11 -Wall -Wextra tests/test_parser.c compiler/lexer.c compiler/parser.c -o /tmp/bal-parser-test
/tmp/bal-parser-test
