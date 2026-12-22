#include "gui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GUI_ITEMS 128
#define GUI_TEXT 512
enum { GUI_TEXT_ITEM, GUI_BUTTON_ITEM, GUI_INPUT_ITEM, GUI_LABEL_ITEM };
static char gui_title[GUI_TEXT] = "BA LANGUAGE";
static char gui_items[GUI_ITEMS][GUI_TEXT];
static char gui_values[GUI_ITEMS][GUI_TEXT];
static int gui_types[GUI_ITEMS];
static char gui_callbacks[GUI_ITEMS][100];
static int gui_count, gui_columns = 1;
static char gui_event_text[GUI_TEXT] = "";
static char gui_bg[32] = "#f3f5f9", gui_fg[32] = "#182230", gui_accent[32] = "#2457d6";
static int gui_width = 640, gui_height = 420;

void bal_gui_reset(void) {
    gui_count = 0; gui_columns = 1; gui_event_text[0] = '\0';
    memset(gui_callbacks, 0, sizeof(gui_callbacks));
    snprintf(gui_title, sizeof(gui_title), "BA LANGUAGE");
    snprintf(gui_bg, sizeof(gui_bg), "#f3f5f9");
    snprintf(gui_fg, sizeof(gui_fg), "#182230");
    snprintf(gui_accent, sizeof(gui_accent), "#2457d6");
    gui_width = 640; gui_height = 420;
    gui_event_text[0] = '\0';
}
int bal_gui_window(const char *title, int width, int height) {
    if (!title || width < 160 || height < 120 || width > 4096 || height > 4096) return 0;
    snprintf(gui_title, sizeof(gui_title), "%s", title);
    gui_width = width; gui_height = height; gui_count = 0;
    gui_event_text[0] = '\0';
    memset(gui_callbacks, 0, sizeof(gui_callbacks));
    return 1;
}
static int add_item(const char *text, const char *initial, int type) {
    if (!text || gui_count >= GUI_ITEMS) return -1;
    int id = gui_count++;
    snprintf(gui_items[id], GUI_TEXT, "%s", text);
    snprintf(gui_values[id], GUI_TEXT, "%s", initial ? initial : "");
    gui_types[id] = type;
    return id;
}
int bal_gui_text(const char *text) { return add_item(text, NULL, GUI_TEXT_ITEM) >= 0; }
int bal_gui_label(const char *text) { return add_item(text, NULL, GUI_LABEL_ITEM) >= 0; }
int bal_gui_button(const char *label) { return add_item(label, NULL, GUI_BUTTON_ITEM) >= 0; }
int bal_gui_on_click(const char *label, const char *function_name) {
    if (!label || !*label || !function_name || !*function_name) return 0;
    int found = -1;
    for (int i = 0; i < gui_count; i++) {
        if (gui_types[i] == GUI_BUTTON_ITEM && strcmp(gui_items[i], label) == 0) {
            if (found >= 0) return 0; /* Labels must uniquely identify a button. */
            found = i;
        }
    }
    if (found < 0) return 0;
    snprintf(gui_callbacks[found], sizeof(gui_callbacks[found]), "%s", function_name);
    return 1;
}
int bal_gui_input(const char *label, const char *initial) { return add_item(label, initial, GUI_INPUT_ITEM); }
int bal_gui_style(const char *background, const char *foreground, const char *accent) {
    if (!background || !foreground || !accent) return 0;
    snprintf(gui_bg, sizeof(gui_bg), "%s", background);
    snprintf(gui_fg, sizeof(gui_fg), "%s", foreground);
    snprintf(gui_accent, sizeof(gui_accent), "%s", accent);
    return 1;
}
int bal_gui_layout(int columns) {
    if (columns < 1 || columns > 6) return 0;
    gui_columns = columns; return 1;
}
const char *bal_gui_value(int index) {
    if (index < 0 || index >= gui_count || gui_types[index] != GUI_INPUT_ITEM) return NULL;
    return gui_values[index];
}
const char *bal_gui_event(void) { return gui_event_text; }
static void html_escape(FILE *f, const char *s) {
    for (; *s; s++) {
        switch (*s) {
            case '&': fputs("&amp;", f); break;
            case '<': fputs("&lt;", f); break;
            case '>': fputs("&gt;", f); break;
            case '"': fputs("&quot;", f); break;
            case '\'': fputs("&#39;", f); break;
            default: fputc((unsigned char)*s, f); break;
        }
    }
}
static void html_attr(FILE *f, const char *s) { html_escape(f, s); }
static int write_browser(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return 0;
    fputs("<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">", f);
    fputs("<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>", f);
    html_escape(f, gui_title);
    fprintf(f, "</title><style>:root{--bg:%s;--fg:%s;--accent:%s}*{box-sizing:border-box}body{font:16px system-ui;margin:0;padding:24px;background:var(--bg);color:var(--fg)}.bal-window{width:min(100%%,%dpx);min-height:%dpx;margin:auto;padding:28px;background:white;border:1px solid #dce2ea;border-radius:16px;box-shadow:0 12px 36px #17203318}h1{font-size:24px;margin:0 0 24px}.bal-controls{display:grid;grid-template-columns:repeat(%d,minmax(0,1fr));gap:14px}.bal-text,.bal-label{margin:8px 0;white-space:pre-wrap}.bal-button{padding:10px 18px;border:0;border-radius:9px;background:var(--accent);color:white;font-weight:600;cursor:pointer}.bal-field{display:flex;flex-direction:column;gap:6px}.bal-field input{width:100%%;padding:10px;border:1px solid #aeb8c7;border-radius:8px;font:inherit}.bal-status{margin-top:18px;min-height:24px;color:var(--fg)}@media(max-width:560px){.bal-controls{grid-template-columns:1fr}}</style></head><body><main class=\"bal-window\"><h1>", gui_bg, gui_fg, gui_accent, gui_width, gui_height, gui_columns);
    html_escape(f, gui_title);
    fputs("</h1><section class=\"bal-controls\">", f);
    for (int i = 0; i < gui_count; i++) {
        if (gui_types[i] == GUI_BUTTON_ITEM) {
            fprintf(f, "<button class=\"bal-button\" type=\"button\" data-label=\""); html_attr(f, gui_items[i]);
            if (gui_callbacks[i][0]) { fputs("\" data-callback=\"", f); html_attr(f, gui_callbacks[i]); }
            fputs("\">", f); html_escape(f, gui_items[i]); fputs("</button>", f);
        } else if (gui_types[i] == GUI_INPUT_ITEM) {
            fputs("<label class=\"bal-field\"><span>", f); html_escape(f, gui_items[i]);
            fputs("</span><input type=\"text\" aria-label=\"", f); html_attr(f, gui_items[i]);
            fputs("\" value=\"", f); html_attr(f, gui_values[i]); fputs("\"></label>", f);
        } else {
            fprintf(f, "<%s class=\"%s\">", gui_types[i] == GUI_LABEL_ITEM ? "strong" : "p",
                gui_types[i] == GUI_LABEL_ITEM ? "bal-label" : "bal-text");
            html_escape(f, gui_items[i]); fprintf(f, "</%s>", gui_types[i] == GUI_LABEL_ITEM ? "strong" : "p");
        }
    }
    fputs("</section><output class=\"bal-status\" aria-live=\"polite\"></output></main><script>document.querySelectorAll('.bal-button').forEach(b=>b.addEventListener('click',()=>{const s=document.querySelector('.bal-status');s.textContent=b.dataset.callback?'BAL callback '+b.dataset.callback+' is registered for native desktop; browser preview cannot execute BAL code.':'Button clicked: '+b.dataset.label}));</script></body></html>\n", f);
    return fclose(f) == 0;
}
#ifdef BAL_GUI_X11
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
static unsigned long x11_color(Display *d, int screen, const char *name, unsigned long fallback) {
    XColor exact, screen_color;
    Colormap cmap = DefaultColormap(d, screen);
    if (XAllocNamedColor(d, cmap, name, &screen_color, &exact)) return screen_color.pixel;
    return fallback;
}
static int show_x11(void) {
    Display *d = XOpenDisplay(NULL);
    if (!d) return 0;
    int screen = DefaultScreen(d);
    unsigned long bg = x11_color(d, screen, gui_bg, WhitePixel(d, screen));
    unsigned long fg = x11_color(d, screen, gui_fg, BlackPixel(d, screen));
    unsigned long accent = x11_color(d, screen, gui_accent, BlackPixel(d, screen));
    Window w = XCreateSimpleWindow(d, RootWindow(d, screen), 80, 80,
        (unsigned)gui_width, (unsigned)gui_height, 1, fg, bg);
    XStoreName(d, w, gui_title);
    XSelectInput(d, w, ExposureMask | KeyPressMask | ButtonPressMask | StructureNotifyMask);
    Atom wm_delete = XInternAtom(d, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(d, w, &wm_delete, 1);
    XMapWindow(d, w);
    GC gc = XCreateGC(d, w, 0, NULL);
    int running = 1, focused = -1;
    int cell_width = gui_width / gui_columns;
    while (running) {
        XEvent e; XNextEvent(d, &e);
        if (e.type == ClientMessage && (Atom)e.xclient.data.l[0] == wm_delete) running = 0;
        else if (e.type == ButtonPress) {
            int col = e.xbutton.x / cell_width;
            int row = (e.xbutton.y - 56) / 56;
            int idx = row * gui_columns + col;
            if (row >= 0 && col >= 0 && col < gui_columns && idx >= 0 && idx < gui_count) {
                if (gui_types[idx] == GUI_INPUT_ITEM) focused = idx;
                else if (gui_types[idx] == GUI_BUTTON_ITEM) {
                    snprintf(gui_event_text, sizeof(gui_event_text), "click:%s", gui_items[idx]);
                    printf("BAL GUI event: button '%s' clicked\n", gui_items[idx]); fflush(stdout);
                    if (gui_callbacks[idx][0]) {
                        if (!bal_gui_dispatch_callback(gui_callbacks[idx])) running = 0;
                    }
                }
            }
        } else if (e.type == KeyPress) {
            char key[16]; KeySym sym; int n = XLookupString(&e.xkey, key, sizeof(key), &sym, NULL);
            if (sym == XK_Escape) running = 0;
            else if (sym == XK_Return) focused = -1;
            else if (focused >= 0) {
                size_t len = strlen(gui_values[focused]);
                if (sym == XK_BackSpace && len) gui_values[focused][len-1] = '\0';
                else if (n > 0 && key[0] >= 32 && len + (size_t)n < GUI_TEXT - 1) {
                    memcpy(gui_values[focused] + len, key, (size_t)n); gui_values[focused][len+n] = '\0';
                }
                XClearArea(d, w, 0, 0, 0, 0, True);
            }
        } else if (e.type == Expose) {
            XSetForeground(d, gc, fg);
            XDrawString(d, w, gc, 24, 36, gui_title, (int)strlen(gui_title));
            for (int i = 0; i < gui_count; i++) {
                int col = i % gui_columns, row = i / gui_columns;
                int x = 20 + col * cell_width, y = 82 + row * 56;
                int width = cell_width - 36;
                if (gui_types[i] == GUI_BUTTON_ITEM) {
                    XSetForeground(d, gc, accent);
                    XFillRectangle(d, w, gc, (unsigned)x, (unsigned)(y - 22), (unsigned)width, 34);
                    XSetForeground(d, gc, WhitePixel(d, screen));
                    XDrawString(d, w, gc, x + 10, y, gui_items[i], (int)strlen(gui_items[i]));
                    XSetForeground(d, gc, fg);
                } else if (gui_types[i] == GUI_INPUT_ITEM) {
                    char line[GUI_TEXT + 32]; snprintf(line, sizeof(line), "%s: %s", gui_items[i], gui_values[i]);
                    XSetForeground(d, gc, fg);
                    XDrawRectangle(d, w, gc, (unsigned)x, (unsigned)(y - 22), (unsigned)width, 36);
                    XDrawString(d, w, gc, x + 8, y, line, (int)strlen(line));
                } else XDrawString(d, w, gc, x + 4, y, gui_items[i], (int)strlen(gui_items[i]));
            }
        }
    }
    XFreeGC(d, gc); XDestroyWindow(d, w); XCloseDisplay(d);
    return 1;
}
#endif
int bal_gui_show(const char *target, const char *output_path) {
    if (!target) return 0;
    if (strcmp(target, "browser") == 0) return write_browser(output_path && *output_path ? output_path : "bal-gui.html");
    if (strcmp(target, "desktop") == 0) {
#ifdef BAL_GUI_X11
        return show_x11();
#else
        return 0;
#endif
    }
    return 0;
}
