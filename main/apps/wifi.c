// wifi.c - Wi-Fi: on/off, the saved network, the networks around, another network by name.
#include "apps.h"
#include "i18n.h"
#include "settings.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <string.h>

#define MAX_AP 20

// rows: 0 switch, 1 saved network (if any), then the scan, then "other network"
static wifi_ap_t aps[MAX_AP];
static int n_aps;
static list_t list;
static uint32_t gen;
static int last_state = -1;
static char pending_ssid[33];

static bool has_saved(void) { return g_set.wifi_ssid[0] != 0; }
static int first_ap(void) { return has_saved() ? 2 : 1; }
static int rows(void) { return g_set.wifi_on ? first_ap() + n_aps + 1 : 1; }

static void refresh(void)
{
    n_aps = wifi_mgr_scan_results(aps, MAX_AP);
    gen = wifi_mgr_scan_gen();
    list_set_n(&list, rows());
}

static void enter(void)
{
    n_aps = 0;
    list_init(&list, rows(), BODY_Y, 99, 18);
    refresh();
    if (g_set.wifi_on) wifi_mgr_scan_start();
}

static void draw_row(int i, int y, bool sel)
{
    const int x = 10, rx = SCR_W - 12;
    if (i == 0) {
        gfx_text(&font_m, x, y + 2, T(S_WIFI_SWITCH), C_TEXT);
        gfx_text_right(&font_b, rx, y + 2, T(g_set.wifi_on ? S_ON : S_OFF), g_set.wifi_on ? C_OK : C_DIM);
        return;
    }
    if (has_saved() && i == 1) {
        wifi_state_t s = wifi_mgr_state();
        const char *st = s == WIFI_CONNECTED ? T(S_WIFI_CONNECTED)
                         : s == WIFI_CONNECTING ? T(S_WIFI_CONNECTING)
                         : wifi_mgr_conn_failed() ? T(S_WIFI_FAILED) : T(S_WIFI_NOT_CONNECTED);
        color_t c = s == WIFI_CONNECTED ? C_OK : wifi_mgr_conn_failed() ? C_ERR : C_DIM;
        int w = gfx_text_w(&font_s, st);
        gfx_text_fit(&font_b, x, y + 2, rx - x - w - 8, g_set.wifi_ssid, C_TEXT);
        gfx_text_right(&font_s, rx, y + 4, st, c);
        return;
    }
    int k = i - first_ap();
    if (k >= n_aps) {
        gfx_text(&font_m, x, y + 2, T(S_WIFI_OTHER), C_DIM);
        return;
    }
    gfx_text_fit(&font_m, x, y + 2, rx - x - 34, aps[k].ssid, C_TEXT);
    ui_wifi_bars(rx - 12, y + 4, rssi_bars(aps[k].rssi), sel ? C_TEXT : C_DIM);
    if (aps[k].auth) gfx_icon(&icon_lock_xs, rx - 26, y + 4, C_DIM);
}

static void draw(void)
{
    ui_bar(T(S_APP_WIFI));
    list_draw(&list, draw_row);
    if (g_set.wifi_on && n_aps == 0) {
        int y = list.y + list.row_h * (first_ap() + 1) + 4;
        gfx_text(&font_s, 12, y, wifi_mgr_scan_busy() ? T(S_WIFI_SCANNING) : T(S_WIFI_NONE), C_DIM);
    }
    ui_hint(wifi_mgr_scan_busy() ? T(S_WIFI_SCANNING) : T(S_HINT_WIFI));
}

static void got_password(const char *pass)
{
    if (!pass) return;
    wifi_mgr_connect(pending_ssid, pass);
    list.sel = 1;
    list_set_n(&list, rows());
    ui_dirty();
}

static void got_ssid(const char *ssid)
{
    if (!ssid || !ssid[0]) return;
    snprintf(pending_ssid, sizeof(pending_ssid), "%s", ssid);
    ui_input(T(S_WIFI_PASSWORD), "", 64, true, got_password);
}

static void forget(void)
{
    wifi_mgr_forget();
    ui_toast(T(S_WIFI_FORGOTTEN));
    list.sel = 0;
    list_set_n(&list, rows());
}

static void open_row(int i)
{
    if (i == 0) {
        g_set.wifi_on = !g_set.wifi_on;
        settings_save();
        wifi_mgr_apply();
        list_set_n(&list, rows());
        if (g_set.wifi_on) wifi_mgr_scan_start();
        ui_dirty();
        return;
    }
    if (has_saved() && i == 1) {
        char q[96];
        snprintf(q, sizeof(q), T(S_WIFI_FORGET_Q), g_set.wifi_ssid);
        ui_confirm(q, forget);
        return;
    }
    int k = i - first_ap();
    if (k >= n_aps) { ui_input(T(S_WIFI_SSID), "", 32, false, got_ssid); return; }
    snprintf(pending_ssid, sizeof(pending_ssid), "%s", aps[k].ssid);
    if (!strcmp(aps[k].ssid, g_set.wifi_ssid) && wifi_mgr_state() != WIFI_CONNECTED && !wifi_mgr_conn_failed()) {
        wifi_mgr_reconnect();
        return;
    }
    if (!aps[k].auth) got_password("");
    else ui_input(T(S_WIFI_PASSWORD), "", 64, true, got_password);
}

static void key(const key_ev_t *e)
{
    if (e->code == K_CHAR && e->ch == 'r' && g_set.wifi_on) { wifi_mgr_scan_start(); ui_dirty(); return; }
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if (n == NAV_OK) { open_row(list.sel); return; }
    if (list_nav(&list, n)) ui_dirty();
}

static void tick(void)
{
    static bool was_busy;
    if (wifi_mgr_scan_gen() != gen) { refresh(); ui_dirty(); }
    int st = wifi_mgr_state() * 2 + wifi_mgr_conn_failed();
    if (st != last_state) { last_state = st; ui_dirty(); }
    if (wifi_mgr_scan_busy() != was_busy) { was_busy = !was_busy; ui_dirty(); }
}

const screen_t wifi_screen = {.enter = enter, .key = key, .tick = tick, .draw = draw};
