# BA LANGUAGE GUI guide

BAL's GUI library is an early native/browser interface layer. It currently supports labels, text, buttons, text inputs, basic color styling, and column layouts.

## Minimal application

```bal
gui_window("My BAL app", 720, 480)
gui_style("#eef3ff", "#182230", "#2457d6")
gui_layout(1)
gui_label("Welcome")
gui_text("Built with BA LANGUAGE")
let name_id = gui_input("Your name", "Josiah")
gui_button("Submit")

gui_show("desktop")
show(gui_event())
show(gui_value(name_id))
```

## API

- `gui_window(title, width, height)` starts a new GUI definition. Width must be 160–4096 and height 120–4096.
- `gui_text(text)` and `gui_label(text)` add read-only text.
- `gui_button(label)` adds a button.
- `gui_on_click(label, callback)` attaches a top-level, zero-argument BAL function to one uniquely named button. The callback runs in the BAL runtime for native X11 clicks.
- `gui_input(label, initial)` adds a text field and returns its zero-based control ID.
- `gui_value(id)` reads the current value. For desktop applications, read it after `gui_show("desktop")` returns.
- `gui_style(background, foreground, accent)` sets CSS/X11 colors.
- `gui_layout(columns)` sets a 1–6 column layout.
- `gui_event()` returns the last native button event (`click:LABEL`) after the desktop window closes.
- `gui_show("browser", "output.html")` writes a standalone HTML preview. Its buttons and text fields respond in the browser, but browser JavaScript does not execute BAL callback functions or synchronize edited values back into the BAL process.
- `gui_show("desktop")` opens the X11 window and blocks until it is closed. Escape closes it.

## Build and run

For the regular interpreter, browser generation does not require X11:

```sh
clang -std=c11 -Wall -Wextra compiler/main.c -o bal
./bal examples/gui_hello.bal
```

For native desktop support, build with X11 development headers and libraries:

```sh
clang -std=c11 -Wall -Wextra -DBAL_GUI_X11 $(pkg-config --cflags x11) compiler/main.c -o bal $(pkg-config --libs x11)
./bal examples/gui_desktop.bal
```

A working X11 display is required. On Android, use a compatible display server such as Termux:X11 and set `DISPLAY` to its display address before launching BAL. A successful X11 build alone does not mean a display server is running.

## Tests and current limitations

Run `bash tests/test_gui.sh`, `bash tests/test_gui_callbacks.sh`, and `bash tests/test_gui_unit.sh`. The test suite verifies browser HTML escaping, controls, callback registration, and GUI state reset. A live desktop interaction test requires an available X11 display; headless Termux sessions without `DISPLAY` cannot exercise mouse/keyboard events.

This is not yet a full cross-platform GUI toolkit. Browser callbacks are preview-only; browser-to-BAL RPC, two-way input binding, native Windows/macOS backends, menus, dialogs, and packaged installers are not implemented.
