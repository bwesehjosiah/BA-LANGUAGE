# A single BAL GUI program can generate a browser app or open a native X11 window.
gui_window("BA LANGUAGE GUI", 760, 520)
gui_style("#eef3ff", "#182230", "#2457d6")
gui_layout(2)

gui_label("Welcome to BA LANGUAGE")
gui_text("Imagine. Code. Build. Achieve.")
let name_id = gui_input("Your name", "Boi Achiver")
gui_button("Say hello")
gui_text("Input id: " + name_id)
show("Initial input value: " + gui_value(name_id))

gui_show("browser", "bal-gui-demo.html")
show("Standalone browser GUI written to bal-gui-demo.html")
