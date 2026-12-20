#!/data/data/com.termux/files/usr/bin/bash
set -euo pipefail

if [ -z "${PREFIX:-}" ] || [ ! -d "$PREFIX" ]; then
  echo "This installer is for Termux on Android." >&2
  exit 1
fi

command -v pkg >/dev/null 2>&1 || {
  echo "Termux package manager (pkg) was not found." >&2
  exit 1
}

pkg update -y
pkg install -y clang git

mkdir -p "${TMPDIR:-$PREFIX/tmp}"
workdir="$(mktemp -d "${TMPDIR:-$PREFIX/tmp}/bal-install.XXXXXX")"
cleanup() { rm -rf "$workdir"; }
trap cleanup EXIT

git clone --depth 1 https://github.com/bwesehjosiah/BA-LANGUAGE.git "$workdir/BA-LANGUAGE"
clang -std=c11 -O2 -Wall -Wextra \
  "$workdir/BA-LANGUAGE/compiler/main.c" \
  -o "$workdir/bal"
install -m 755 "$workdir/bal" "$PREFIX/bin/bal"

printf '\nBA LANGUAGE installed successfully.\n'
printf 'Try: bal %s\n' 'examples/hello.bal'
printf 'Open the BAL documentation: https://github.com/bwesehjosiah/BA-LANGUAGE\n'
