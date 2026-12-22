function on_submit() {
    show("Submit callback executed inside BAL!")
}

gui_window("BAL GUI Callbacks", 720, 480)
gui_style("#eef3ff", "#182230", "#2457d6")
gui_label("Native GUI callback example")
gui_text("Click Submit to execute the BAL function.")
gui_button("Submit")
gui_on_click("Submit", on_submit)
gui_show("desktop")
