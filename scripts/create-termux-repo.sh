#!/data/data/com.termux/files/usr/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="${1:-$ROOT/repo}"
PACKAGE="${2:-}"
if [[ -z "$PACKAGE" ]]; then
  PACKAGE="$(find "$ROOT/dist" -maxdepth 1 -name 'bal_*_aarch64.deb' -type f | sort | tail -1)"
fi
if [[ ! -f "$PACKAGE" ]]; then
  echo "Usage: $0 [repo-directory] [package.deb]" >&2
  exit 1
fi
VERSION="$(dpkg-deb -f "$PACKAGE" Version)"
ARCH="$(dpkg-deb -f "$PACKAGE" Architecture)"
if [[ "$ARCH" != "aarch64" ]]; then
  echo "Expected aarch64 package, got $ARCH" >&2
  exit 1
fi
POOL="$REPO_DIR/pool/main/b/bal"
INDEX="$REPO_DIR/dists/stable/main/binary-aarch64"
mkdir -p "$POOL" "$INDEX"
cp "$PACKAGE" "$POOL/"
FILE="pool/main/b/bal/$(basename "$PACKAGE")"
{
  for FIELD in Package Version Architecture Section Priority Depends Maintainer Description; do
    VALUE="$(dpkg-deb -f "$PACKAGE" "$FIELD" 2>/dev/null || true)"
    if [[ -n "$VALUE" ]]; then printf '%s: %s\n' "$FIELD" "$VALUE"; fi
  done
  printf 'Filename: %s\n' "$FILE"
  printf 'Size: %s\n' "$(wc -c < "$POOL/$(basename "$PACKAGE")" | tr -d ' ')"
  printf 'SHA256: %s\n' "$(sha256sum "$POOL/$(basename "$PACKAGE")" | cut -d' ' -f1)"
  printf '\n'
} > "$INDEX/Packages"
gzip -9 -c "$INDEX/Packages" > "$INDEX/Packages.gz"
cd "$REPO_DIR/dists/stable"
PACKAGES_PATH="main/binary-aarch64/Packages"
GZ_PATH="$PACKAGES_PATH.gz"
{
  printf 'Origin: BA-LANGUAGE\nLabel: BA LANGUAGE\nSuite: stable\nCodename: stable\nDate: %s\nArchitectures: aarch64\nComponents: main\nDescription: BA LANGUAGE Termux packages\n' "$(date -Ru)"
  printf 'SHA256:\n'
  for F in "$PACKAGES_PATH" "$GZ_PATH"; do
    printf ' %s %s %s\n' "$(sha256sum "$F" | cut -d' ' -f1)" "$(wc -c < "$F" | tr -d ' ')" "$F"
  done
} > dists/stable/Release
printf 'BA LANGUAGE Termux repository prepared in %s (bal %s, %s).\n' "$REPO_DIR" "$VERSION" "$ARCH"
