// grove_app.c - Grove port: scans the I2C bus on port A every 2 s and names the units it
// knows (core.c). The first step of every sensor app: it shows whether the unit is wired and
// powered (side switch on 5VOUT when on battery).
#include "apps.h"
#include "grove.h"
#include "i18n.h"
#include <stdio.h>
#include <string.h>

#define MAX_DEV 16
static uint8_t found[MAX_DEV];
static int n_found;          // -1: bus stuck
static bool scanned;
static int ticks;
static list_t list;

static void scan(void)
{
    uint8_t now[MAX_DEV];
    int n = grove_scan(now, MAX_DEV);
    bool changed = !scanned || n != n_found || (n > 0 && memcmp(now, found, n));
    if (n > 0) memcpy(found, now, n);
    n_found = n;
    scanned = true;
    if (changed) {
        list_set_n(&list, n > 0 ? n : 0);
        ui_dirty();
    }
}

static void enter(void)
{
    scanned = false;
    n_found = 0;
    ticks = 0;
    list_init(&list, 0, BODY_Y + 21, 78, 26);
    grove_open();
    scan();
}

static void leave(void) { grove_close(); }

// the four pins as printed on the case: G, 5V, G2, G1
static void pins(int x, int y)
{
    static const struct { const char *t; color_t bg, fg; } P[] = {
        {"G", RGB(20, 20, 20), C_TEXT}, {"5V", RGB(222, 52, 46), C_TEXT},
        {"G2 SDA", RGB(240, 200, 40), RGB(20, 20, 20)}, {"G1 SCL", RGB(235, 235, 235), RGB(20, 20, 20)},
    };
    for (int i = 0; i < 4; i++) {
        int w = gfx_text_w(&font_s, P[i].t) + 10;
        gfx_rrect(x, y, w, 15, 3, P[i].bg);
        gfx_text(&font_s, x + 5, y + 1, P[i].t, P[i].fg);
        x += w + 3;
    }
    gfx_text(&font_s, x + 4, y + 1, "PORT.A", C_ACC);
}

static void row(int i, int y, bool sel)
{
    char a[8];
    snprintf(a, sizeof(a), "0x%02X", found[i]);
    gfx_text(&font_b, 12, y + 6, a, sel ? C_ACC : C_ACC2);
    const char *name = grove_unit_name(found[i]);
    const char *chip = grove_unit_chip(found[i]);
    gfx_text_fit(&font_m, 56, y + 2, SCR_W - 66, name ? name : T(S_GROVE_UNKNOWN), C_TEXT);
    if (chip) gfx_text_fit(&font_s, 56, y + 14, SCR_W - 66, chip, C_DIM);
}

static void draw(void)
{
    ui_bar(T(S_APP_GROVE));
    pins(8, BODY_Y + 2);
    if (n_found < 0) {
        gfx_text_box(&font_m, 10, BODY_Y + 28, SCR_W - 20, 4, T(S_GROVE_STUCK), C_ERR);
    } else if (n_found == 0) {
        gfx_icon(&icon_grove, 10, BODY_Y + 30, C_LINE);
        gfx_text_box(&font_m, 54, BODY_Y + 26, SCR_W - 62, 5, T(S_GROVE_NONE), C_TEXT);
    } else {
        list_draw(&list, row);
    }
    ui_hint(T(S_HINT_GROVE));
}

static void key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if (n == NAV_OK && n_found > 0) {
        uint8_t a = found[list.sel];
        char title[40], text[160];
        snprintf(title, sizeof(title), "0x%02X", a);
        const char *chip = grove_unit_chip(a);
        snprintf(text, sizeof(text), T(chip ? S_GROVE_DETAIL : S_GROVE_DETAIL_UNKNOWN),
                 grove_unit_name(a) ? grove_unit_name(a) : "", chip ? chip : "");
        ui_message(title, text);
        return;
    }
    if (list_nav(&list, n)) ui_dirty();
}

static void tick(void)
{
    if (ui_top() != &grove_screen) return;   // a message is open over it
    if (++ticks % 20 == 0) scan();
}

const screen_t grove_screen = {.enter = enter, .leave = leave, .key = key, .tick = tick, .draw = draw};
