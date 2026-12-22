#!/data/data/com.termux/files/usr/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
cd "$ROOT"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
cat > "$TMP/gui-unit.c" <<'C'
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../compiler/gui.h"
int main(int argc, char **argv) {
    assert(argc == 2);
    bal_gui_reset();
    assert(bal_gui_window("Unit <test>", 640, 420));
    assert(bal_gui_label("Welcome & test"));
    assert(bal_gui_button("Submit"));
    assert(bal_gui_on_click("Submit", "on_submit"));
    int input = bal_gui_input("Name", "Josiah");
    assert(input == 2);
    assert(strcmp(bal_gui_value(input), "Josiah") == 0);
    assert(bal_gui_style("#ffffff", "#111111", "#2255aa"));
    assert(bal_gui_layout(2));
    assert(bal_gui_show("browser", argv[1]));
    bal_gui_reset();
    assert(bal_gui_value(input) == NULL);
    assert(strcmp(bal_gui_event(), "") == 0);
    puts("BAL GUI state and reset tests passed");
    return 0;
}
C
clang -std=c11 -Wall -Wextra -Icompiler "$TMP/gui-unit.c" compiler/gui.c -o "$TMP/gui-unit"
"$TMP/gui-unit" "$TMP/unit.html"
grep -q 'Unit &lt;test&gt;' "$TMP/unit.html"
grep -q 'data-callback="on_submit"' "$TMP/unit.html"
grep -q 'Name' "$TMP/unit.html"
echo 'BAL GUI unit tests passed'
