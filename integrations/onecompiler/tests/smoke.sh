#!/usr/bin/env sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)"
TMP="${TMPDIR:-/tmp}/bal-onecompiler-smoke-$$"
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
mkdir -p "$TMP"
CC="${CC:-cc}"
"$CC" -std=c11 -O2 -Wall -Wextra "$ROOT/compiler/main.c" -lm -o "$TMP/bal"
hello="$("$TMP/bal" "$ROOT/integrations/onecompiler/examples/hello.bal")"
printf '%s\n' "$hello" | grep -qx 'Hello from BA LANGUAGE!'
functions="$("$TMP/bal" "$ROOT/integrations/onecompiler/examples/functions.bal")"
printf '%s\n' "$functions" | grep -qx '144'
"$TMP/bal" --check "$ROOT/integrations/onecompiler/examples/hello.bal" >/dev/null
printf '%s\n' 'OneCompiler BAL integration smoke tests passed.'
