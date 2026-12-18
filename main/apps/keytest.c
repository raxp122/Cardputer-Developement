// keytest.c - the keyboard drawn as it is printed: held keys light up, the last event is
// written below. Useful to check the matrix on a new board. fn + esc (or G0) leaves.
#include "apps.h"
#include "i18n.h"
#include "kbd.h"
#include <stdio.h>
#include <string.h>

static uint64_t shown;
static char last[48];

static void enter(void) { shown = 0; last[0] = 0; }

#define CW 16
#define CH 17
#define X0 ((SCR_W - KBD_COLS * (CW + 1)) / 2)
#define Y0 (BODY_Y + 2)

static void draw(void)
{
    ui_bar(T(S_APP_KEYS));
    uint64_t held = kbd_held();
    for (int k = 0; k < KBD_KEYS; k++) {
        int x = X0 + (k % KBD_COLS) * (CW + 1), y = Y0 + (k / KBD_COLS) * (CH + 1);
        bool on = held & (1ULL << k);
        bool mod = k == KID_FN || k == KID_SHIFT || k == KID_CTRL || k == KID_OPT || k == KID_ALT;
        gfx_rrect(x, y, CW, CH, 3, on ? C_ACC : mod ? gfx_mix(C_PANEL, C_ACC2, 50) : C_PANEL);
        const char *l = key_label(k);
        char s[3];
        if (gfx_text_w(&font_s, l) > CW - 2) { s[0] = l[0]; s[1] = l[1]; s[2] = 0; l = s; }
        gfx_text_center(&font_s, x + CW / 2, y + 3, l, on ? C_BG : C_TEXT);
    }
    int y = Y0 + 4 * (CH + 1) + 3;
    gfx_text(&font_s, 8, y, T(S_KEYS_LAST), C_DIM);
    gfx_text_fit(&font_b, 80, y - 1, SCR_W - 88, last[0] ? last : "-", C_TEXT);
    ui_hint(T(S_HINT_KEYS));
}

static const char *code_name(const key_ev_t *e)
{
    static char b[16];
    switch (e->code) {
    case K_ENTER: return "enter";
    case K_BACKSPACE: return "backspace";
    case K_DELETE: return "delete";
    case K_TAB: return "tab";
    case K_ESC: return "esc";
    case K_UP: return "up";
    case K_DOWN: return "down";
    case K_LEFT: return "left";
    case K_RIGHT: return "right";
    case K_CHAR:
        if (e->ch == ' ') return "space";
        snprintf(b, sizeof(b), "'%c'", e->ch);
        return b;
    default:
        if (e->code >= K_F1 && e->code <= K_F12) { snprintf(b, sizeof(b), "F%d", e->code - K_F1 + 1); return b; }
        return "?";
    }
}

static void key(const key_ev_t *e)
{
    if (e->code == K_ESC) { ui_pop(); return; }
    snprintf(last, sizeof(last), "%s%s%s%s%s%s", code_name(e),
             e->mods & MOD_SHIFT ? " +shift" : "", e->mods & MOD_FN ? " +fn" : "",
             e->mods & MOD_CTRL ? " +ctrl" : "", e->mods & MOD_OPT ? " +opt" : "",
             e->mods & MOD_ALT ? " +alt" : "");
    ui_dirty();
}

static void tick(void)
{
    uint64_t h = kbd_held();
    if (h != shown) { shown = h; ui_dirty(); }
}

const screen_t keys_screen = {.enter = enter, .key = key, .tick = tick, .draw = draw};
