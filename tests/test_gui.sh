#!/data/data/com.termux/files/usr/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
BIN="./bal-gui-test"
OUT="$(mktemp)"
HTML="$(mktemp)"
trap 'rm -f "$OUT" "$OUT.bal" "$HTML" "$BIN" "$OUT.log"' EXIT
clang -std=c11 -Wall -Wextra compiler/main.c -o "$BIN"
cat > "$OUT" <<'BAL'
gui_window("GUI & Test", 640, 420)
gui_style("#ffffff", "#111111", "#2255aa")
gui_layout(2)
gui_label("Main <BAL> label")
gui_text("Hello <BAL> & friends")
let field = gui_input("Display name", "Josiah")
gui_button("Run action")
show(gui_value(field))
gui_show("browser", "HTML_PATH")
BAL
sed "s|HTML_PATH|$HTML|" "$OUT" > "$OUT.bal"
./"$BIN" "$OUT.bal" > "$OUT.log"
grep -q 'GUI &amp; Test' "$HTML"
grep -q 'Hello &lt;BAL&gt; &amp; friends' "$HTML"
grep -q 'Main &lt;BAL&gt; label' "$HTML"
grep -q 'Display name' "$HTML"
grep -q 'value="Josiah"' "$HTML"
grep -q 'Run action' "$HTML"
grep -q -- '--bg:#ffffff' "$HTML"
grep -q 'repeat(2,minmax' "$HTML"
grep -q 'Josiah' "$OUT.log"
rm -f "$OUT.bal" "$OUT.log"
echo "BAL GUI browser tests passed"
