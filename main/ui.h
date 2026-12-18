// ui.h - stack of screens, status bar, lists, text input, dialogs, toasts.
// Everything here runs in the UI task (main.c): other tasks use ui_toast_async().
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "core.h"
#include "gfx.h"

// theme
#define C_BG     RGB(13, 14, 19)
#define C_PANEL  RGB(28, 30, 38)
#define C_LINE   RGB(50, 53, 64)
#define C_TEXT   RGB(238, 238, 242)
#define C_DIM    RGB(138, 141, 152)
#define C_ACC    RGB(255, 106, 61)     // the orange of the fn key
#define C_ACC2   RGB(64, 196, 190)     // the teal of the opt key
#define C_OK     RGB(92, 206, 128)
#define C_WARN   RGB(255, 196, 70)
#define C_ERR    RGB(255, 86, 86)

#define BAR_H    18                    // status bar
#define HINT_Y   (SCR_H - 12)          // hint line at the bottom
#define BODY_Y   (BAR_H + 3)

typedef struct screen {
    void (*enter)(void);               // pushed
    void (*resume)(void);              // on top again after the one above was closed
    void (*leave)(void);               // closed
    void (*key)(const key_ev_t *e);
    void (*tick)(void);                // every 100 ms while on top
    void (*draw)(void);
    void (*frame)(uint32_t now_ms);    // every turn of the main loop (10 ms) while on top
} screen_t;

void ui_init(const screen_t *root);
void ui_push(const screen_t *s);
void ui_pop(void);
void ui_home(void);                    // back to the root screen
const screen_t *ui_top(void);
void ui_dirty(void);                   // draw again at the next frame

// main loop
void ui_key(const key_ev_t *e);
void ui_tick(void);
void ui_frame(uint32_t now_ms);
bool ui_needs_draw(void);
void ui_draw(void);

void ui_toast(const char *msg);
void ui_toast_async(const char *msg);  // from any task

// drawing helpers
void ui_bar(const char *title);        // status bar: title, time, Wi-Fi, battery
void ui_hint(const char *text);        // key hints at the bottom
void ui_progress(int x, int y, int w, int h, int pct, color_t c);
void ui_battery(int x, int y, int pct, color_t c);   // 18x9
void ui_wifi_bars(int x, int y, int bars, color_t c); // 13x9

// a scrolling list: rows of row_h pixels between y and y + h
typedef struct {
    int n, sel, top;
    int y, h, row_h;
} list_t;
void list_init(list_t *l, int n, int y, int h, int row_h);
void list_set_n(list_t *l, int n);
bool list_nav(list_t *l, nav_t nav);   // true if the selection moved
// draws the visible rows with row(i, y, selected) and a scroll bar
void list_draw(list_t *l, void (*row)(int i, int y, bool sel));
void ui_row_bg(int y, int h, bool sel); // the selection pill

// text input on its own screen; done(NULL) when cancelled
void ui_input(const char *title, const char *initial, int maxlen, bool secret,
              void (*done)(const char *text));
// question with yes / no; yes() runs on confirmation
void ui_confirm(const char *question, void (*yes)(void));
// message box closed by any key
void ui_message(const char *title, const char *text);
