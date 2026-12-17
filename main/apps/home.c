// home.c - the launcher: a carousel of apps. , / (or fn + arrows) move, ok opens.
#include "apps.h"
#include "i18n.h"
#include "ota.h"
#include "sd.h"
#include "settings.h"
#include "wifi_mgr.h"
#include <stdio.h>

typedef struct {
    str_t name;
    const icon_t *big, *small;
    color_t color;
    const screen_t *scr;
} app_t;

static const app_t APPS[] = {
    {S_APP_APPS, &icon_apps, &icon_apps_s, C_ACC, &apps_screen},
    {S_APP_WIFI, &icon_wifi, &icon_wifi_s, RGB(66, 133, 244), &wifi_screen},
    {S_APP_UPDATE, &icon_update, &icon_update_s, RGB(62, 182, 106), &update_screen},
    {S_APP_SETTINGS, &icon_gear, &icon_gear_s, RGB(120, 124, 140), &settings_screen},
    {S_APP_INFO, &icon_info, &icon_info_s, C_ACC2, &info_screen},
    {S_APP_KEYS, &icon_keys, &icon_keys_s, RGB(170, 110, 240), &keys_screen},
    {S_APP_GROVE, &icon_grove, &icon_grove_s, RGB(230, 180, 40), &grove_screen},
};
#define N_APPS ((int)(sizeof(APPS) / sizeof(APPS[0])))

static int sel;
static int apps_n = -2;   // folders on the microSD, read when the home shows
static int sig = -1;      // what the subtitles depend on

static int signature(void) { return (wifi_mgr_state() * 16 + ota_state()) * 2 + sd_mounted(); }

static void subtitle(int i, char *out, size_t n)
{
    switch (APPS[i].name) {
    case S_APP_APPS:
        if (apps_n < 0) snprintf(out, n, "%s", T(S_SUB_NO_SD));
        else snprintf(out, n, T(S_SUB_APPS_N), apps_n);
        break;
    case S_APP_WIFI: {
        wifi_state_t s = wifi_mgr_state();
        if (s == WIFI_CONNECTED) snprintf(out, n, "%s", g_set.wifi_ssid);
        else if (s == WIFI_CONNECTING) snprintf(out, n, "%s", T(S_WIFI_CONNECTING));
        else if (s == WIFI_OFF) snprintf(out, n, "%s", T(S_OFF));
        else snprintf(out, n, "%s", T(S_SUB_NOT_CONNECTED));
        break;
    }
    case S_APP_UPDATE:
        if (ota_state() == OTA_AVAILABLE) snprintf(out, n, T(S_SUB_UPDATE_NEW), ota_latest());
        else snprintf(out, n, T(S_SUB_VERSION), ota_current());
        break;
    case S_APP_SETTINGS: snprintf(out, n, "%s", T(S_SUB_SETTINGS)); break;
    case S_APP_INFO: snprintf(out, n, "%s", T(S_SUB_INFO)); break;
    case S_APP_KEYS: snprintf(out, n, "%s", T(S_SUB_KEYS)); break;
    case S_APP_GROVE: snprintf(out, n, "%s", T(S_SUB_GROVE)); break;
    default: out[0] = 0;
    }
}

static void enter(void) { apps_n = sdapps_count(); sig = signature(); }

static void tick(void)
{
    int s = signature();
    if (s == sig) return;
    if ((s & 1) != (sig & 1)) apps_n = sdapps_count();   // microSD inserted or removed
    sig = s;
    ui_dirty();
}

static void draw_tile(int cx, int cy, int size, int r, const app_t *a, const icon_t *ic, int bright)
{
    color_t bg = gfx_mix(C_BG, a->color, bright);
    gfx_rrect(cx - size / 2, cy - size / 2, size, size, r, bg);
    if (ic) gfx_icon(ic, cx - ic->w / 2, cy - ic->h / 2, gfx_mix(C_BG, C_TEXT, bright));
}

static void draw(void)
{
    ui_bar("TesseraOS");
    const int cy = 52;
    // far neighbours, near neighbours, then the selected app on top
    for (int d = 2; d >= 1; d--) {
        for (int s = -1; s <= 1; s += 2) {
            int i = ((sel + s * d) % N_APPS + N_APPS) % N_APPS;
            if (d == 2) draw_tile(120 + s * 106, cy, 26, 7, &APPS[i], NULL, 70);
            else draw_tile(120 + s * 62, cy, 40, 10, &APPS[i], APPS[i].small, 140);
        }
    }
    draw_tile(120, cy, 60, 15, &APPS[sel], APPS[sel].big, 255);
    gfx_text_center(&font_l, 120, 86, T(APPS[sel].name), C_TEXT);
    char sub[64];
    subtitle(sel, sub, sizeof(sub));
    int w = gfx_text_w(&font_s, sub);
    if (w > SCR_W - 20) gfx_text_fit(&font_s, 10, 106, SCR_W - 20, sub, C_DIM);
    else gfx_text_center(&font_s, 120, 106, sub, C_DIM);
    // position dots
    int dx = 120 - (N_APPS * 8) / 2 + 2;
    for (int i = 0; i < N_APPS; i++)
        gfx_circle(dx + i * 8, 124, i == sel ? 2 : 1, i == sel ? C_ACC : C_LINE);
}

static void key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (n == NAV_LEFT || n == NAV_UP) sel = (sel + N_APPS - 1) % N_APPS;
    else if (n == NAV_RIGHT || n == NAV_DOWN) sel = (sel + 1) % N_APPS;
    else if (n == NAV_OK) { ui_push(APPS[sel].scr); return; }
    else if (n == NAV_HOME) sel = 0;   // G0 on the home: back to the first app
    else if (e->code == K_CHAR && e->ch >= '1' && e->ch < '1' + N_APPS) { ui_push(APPS[e->ch - '1'].scr); return; }
    else return;
    ui_dirty();
}

const screen_t home_screen = {.enter = enter, .resume = enter, .key = key, .tick = tick, .draw = draw};
