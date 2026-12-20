#!/data/data/com.termux/files/usr/bin/bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PREFIX="${PREFIX:-/data/data/com.termux/files/usr}"
ARCH="$(dpkg --print-architecture)"
VERSION="${BAL_VERSION:-$(sed -n 's/^Version: //p' "$ROOT/packaging/termux/control" | head -1)}"

if [[ "$ARCH" != "aarch64" ]]; then
  echo "Unsupported Termux architecture: $ARCH (currently building aarch64 only)." >&2
  exit 1
fi
if [[ -z "$VERSION" ]]; then
  echo "Could not determine BAL package version." >&2
  exit 1
fi

WORK="$(mktemp -d "${TMPDIR:-$PREFIX/tmp}/bal-package.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/pkg/data/data/com.termux/files/usr/bin"
clang -std=c11 -O2 -Wall -Wextra "$ROOT/compiler/main.c" \
  -o "$WORK/pkg/data/data/com.termux/files/usr/bin/bal"
chmod 755 "$WORK/pkg/data/data/com.termux/files/usr/bin/bal"
sed "s/^Version: .*/Version: $VERSION/" "$ROOT/packaging/termux/control" > "$WORK/control"
mkdir -p "$WORK/pkg/DEBIAN"
chmod 755 "$WORK/pkg" "$WORK/pkg/DEBIAN" "$WORK/pkg/data" "$WORK/pkg/data/data" "$WORK/pkg/data/data/com.termux" "$WORK/pkg/data/data/com.termux/files" "$WORK/pkg/data/data/com.termux/files/usr" "$WORK/pkg/data/data/com.termux/files/usr/bin"
cp "$WORK/control" "$WORK/pkg/DEBIAN/control"
mkdir -p "$ROOT/dist"
dpkg-deb --build --root-owner-group "$WORK/pkg" \
  "$ROOT/dist/bal_${VERSION}_${ARCH}.deb" >/dev/null

echo "Built: $ROOT/dist/bal_${VERSION}_${ARCH}.deb"
dpkg-deb --info "$ROOT/dist/bal_${VERSION}_${ARCH}.deb"
