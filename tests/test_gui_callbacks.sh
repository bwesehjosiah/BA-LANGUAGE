#!/data/data/com.termux/files/usr/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
BIN="./bal-gui-callback-test"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP" "$BIN"' EXIT
clang -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
cat > "$TMP/valid.bal" <<'BAL'
function on_submit() {
    show("callback reached")
}
gui_window("Callback test", 640, 420)
gui_button("Submit")
gui_on_click("Submit", on_submit)
gui_show("browser", "HTML_PATH")
BAL
sed "s|HTML_PATH|$TMP/callback.html|" "$TMP/valid.bal" > "$TMP/valid-run.bal"
"$BIN" "$TMP/valid-run.bal" > "$TMP/valid.log"
grep -q 'data-callback="on_submit"' "$TMP/callback.html"
grep -q 'browser preview cannot execute BAL code' "$TMP/callback.html"

cat > "$TMP/missing-function.bal" <<'BAL'
gui_window("Callback test", 640, 420)
gui_button("Submit")
gui_on_click("Submit", missing_handler)
BAL
if "$BIN" "$TMP/missing-function.bal" > "$TMP/missing-function.log" 2>&1; then
    echo 'undefined callback unexpectedly passed' >&2; exit 1
fi
grep -q "callback function 'missing_handler' is not defined" "$TMP/missing-function.log"

cat > "$TMP/missing-button.bal" <<'BAL'
function on_submit() { show("called") }
gui_window("Callback test", 640, 420)
gui_button("Submit")
gui_on_click("Missing", on_submit)
BAL
if "$BIN" "$TMP/missing-button.bal" > "$TMP/missing-button.log" 2>&1; then
    echo 'missing button unexpectedly passed' >&2; exit 1
fi
grep -q "could not find one unique button named 'Missing'" "$TMP/missing-button.log"

echo 'BAL GUI callback registration tests passed'
