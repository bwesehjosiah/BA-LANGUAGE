#!/data/data/com.termux/files/usr/bin/bash
set -euo pipefail

if [[ -z "${PREFIX:-}" || ! -d "$PREFIX" ]] || ! command -v pkg >/dev/null 2>&1; then
  echo "Run this installer inside Termux on Android." >&2
  exit 1
fi

REPO_URL="https://raw.githubusercontent.com/bwesehjosiah/BA-LANGUAGE/gh-pages"
SOURCE_FILE="$PREFIX/etc/apt/sources.list.d/ba-language.list"
mkdir -p "$(dirname "$SOURCE_FILE")"
printf 'deb [trusted=yes arch=aarch64] %s stable main\n' "$REPO_URL" > "$SOURCE_FILE"
pkg update
pkg install -y bal
printf '\nBA LANGUAGE installed successfully.\n'
printf 'Run BAL programs with: bal your_file.bal\n'
