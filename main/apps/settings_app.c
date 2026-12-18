// settings_app.c - Settings: a list; , / change a value, ok opens the rows with a screen.
#include "apps.h"
#include "board.h"
#include "i18n.h"
#include "ota.h"
#include "settings.h"
#include <stdio.h>

typedef enum { R_WIFI, R_BRIGHT, R_SLEEP, R_LANG, R_TZ, R_OTA_AUTO, R_UPDATES, R_KEYS, R_INFO, R_RESET, R_COUNT } row_t;

static const uint16_t SLEEPS[] = {15, 30, 60, 120, 300, 0};
#define N_SLEEPS ((int)(sizeof(SLEEPS) / sizeof(SLEEPS[0])))

static list_t list;
static bool changed;

static void enter(void)
{
    list_init(&list, R_COUNT, BODY_Y, 99, 18);
    changed = false;
}

static void leave(void)
{
    if (changed) settings_save();
}

static str_t label(int i)
{
    static const str_t L[R_COUNT] = {S_APP_WIFI, S_SET_BRIGHTNESS, S_SET_SLEEP, S_SET_LANG, S_SET_TZ,
                                     S_SET_OTA_AUTO, S_APP_UPDATE, S_APP_KEYS, S_APP_INFO, S_SET_RESET};
    return L[i];
}

static void value(int i, char *t, size_t n)
{
    t[0] = 0;
    switch (i) {
    case R_BRIGHT: snprintf(t, n, "%d%%", g_set.brightness); break;
    case R_SLEEP:
        if (!g_set.sleep_s) snprintf(t, n, "%s", T(S_NEVER));
        else if (g_set.sleep_s < 60) snprintf(t, n, "%d s", g_set.sleep_s);
        else snprintf(t, n, "%d min", g_set.sleep_s / 60);
        break;
    case R_LANG: snprintf(t, n, "%s", T(S_LANG_NAME)); break;
    case R_TZ: snprintf(t, n, "%s", TZONES[g_set.tz].name); break;
    case R_OTA_AUTO: snprintf(t, n, "%s", T(g_set.ota_auto ? S_SET_AUTO : S_SET_MANUAL)); break;
    case R_WIFI: case R_UPDATES: case R_KEYS: case R_INFO: snprintf(t, n, ">"); break;
    }
}

static bool has_value(int i) { return i == R_BRIGHT || i == R_SLEEP || i == R_LANG || i == R_TZ || i == R_OTA_AUTO; }

static void row(int i, int y, bool sel)
{
    char v[40];
    value(i, v, sizeof(v));
    int vw = gfx_text_w(&font_b, v);
    gfx_text_fit(&font_m, 10, y + 2, SCR_W - vw - 40, T(label(i)), i == R_RESET ? C_WARN : C_TEXT);
    if (has_value(i) && sel) {
        gfx_text_right(&font_b, SCR_W - 22, y + 2, v, C_ACC);
        gfx_text(&font_b, SCR_W - 18, y + 2, ">", C_DIM);
        gfx_text_right(&font_b, SCR_W - 26 - vw, y + 2, "<", C_DIM);
    } else {
        gfx_text_right(&font_b, SCR_W - 14, y + 2, v, has_value(i) ? C_TEXT : C_DIM);
    }
}

static void draw(void)
{
    ui_bar(T(S_APP_SETTINGS));
    list_draw(&list, row);
    ui_hint(T(S_HINT_SETTINGS));
}

static int find_sleep(void)
{
    for (int k = 0; k < N_SLEEPS; k++)
        if (SLEEPS[k] == g_set.sleep_s) return k;
    return 2;
}

static void change(int i, int d)
{
    switch (i) {
    case R_BRIGHT: {
        int b = g_set.brightness + d * 10;
        if (b > 100) b = 100;
        if (b < 10) b = g_set.brightness > 10 ? 10 : 5;
        g_set.brightness = (uint8_t)b;
        board_backlight(b);
        break;
    }
    case R_SLEEP: g_set.sleep_s = SLEEPS[(find_sleep() + d + N_SLEEPS) % N_SLEEPS]; break;
    case R_LANG: g_set.lang = (g_set.lang + 1) % LANG_COUNT; break;
    case R_TZ: g_set.tz = (uint8_t)((g_set.tz + d + TZONES_N) % TZONES_N); settings_apply_tz(); break;
    case R_OTA_AUTO: g_set.ota_auto = !g_set.ota_auto; if (g_set.ota_auto) ota_auto_start(); break;
    default: return;
    }
    changed = true;
    ui_dirty();
}

static void do_reset(void)
{
    settings_reset();
    board_backlight(g_set.brightness);
    changed = false;
    ui_toast(T(S_SET_RESET_DONE));
}

static void key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if ((n == NAV_LEFT || n == NAV_RIGHT) && has_value(list.sel)) { change(list.sel, n == NAV_LEFT ? -1 : 1); return; }
    if (n == NAV_OK) {
        switch (list.sel) {
        case R_WIFI: ui_push(&wifi_screen); return;
        case R_UPDATES: ui_push(&update_screen); return;
        case R_KEYS: ui_push(&keys_screen); return;
        case R_INFO: ui_push(&info_screen); return;
        case R_RESET: ui_confirm(T(S_SET_RESET_Q), do_reset); return;
        default: change(list.sel, 1); return;
        }
    }
    if (list_nav(&list, n)) ui_dirty();
}

const screen_t settings_screen = {.enter = enter, .leave = leave, .key = key, .draw = draw};
