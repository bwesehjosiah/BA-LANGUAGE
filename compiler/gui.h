#ifndef BAL_GUI_H
#define BAL_GUI_H
int bal_gui_window(const char *title, int width, int height);
int bal_gui_text(const char *text);
int bal_gui_label(const char *text);
int bal_gui_button(const char *label);
int bal_gui_on_click(const char *label, const char *function_name);
int bal_gui_dispatch_callback(const char *function_name);
int bal_gui_input(const char *label, const char *initial);
int bal_gui_style(const char *background, const char *foreground, const char *accent);
int bal_gui_layout(int columns);
const char *bal_gui_value(int index);
const char *bal_gui_event(void);
int bal_gui_show(const char *target, const char *output_path);
void bal_gui_reset(void);
#endif
