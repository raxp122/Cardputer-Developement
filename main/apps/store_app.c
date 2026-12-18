// store_app.c - the app catalogue (store.h): the list comes from the last release and stays on
// the microSD, so it shows also without Wi-Fi. ok installs or updates an app, or opens it once
// it is up to date; r reloads the list.
#include "apps.h"
#include "appfs.h"
#include "i18n.h"
#include "lapp.h"
#include "store.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STORE_MAX 32

enum { ST_NEW, ST_INSTALLED, ST_UPDATE };

static store_item_t *items;    // only while the screen is open
static uint8_t *status;
static int n_items = -1;       // -1: no catalogue on the microSD yet
static list_t list;
static char installing[25];    // id being installed
static char error[80];

static void reload(void)
{
    if (!items) items = malloc(sizeof(store_item_t) * STORE_MAX);
    if (!status) status = malloc(STORE_MAX);
    if (!items || !status) { n_items = -1; return; }
    n_items = store_read(items, STORE_MAX);
    for (int i = 0; i < n_items; i++) {
        app_info_t a;
        if (!app_info(items[i].id, &a)) status[i] = ST_NEW;
        else status[i] = version_compare(items[i].version, a.version) > 0 ? ST_UPDATE : ST_INSTALLED;
    }
    int sel = list.sel;
    list_init(&list, n_items > 0 ? n_items : 0, BODY_Y, 99, 33);
    if (sel < list.n) list.sel = sel;
}

static void fetch(void)
{
    error[0] = 0;
    if (wifi_mgr_state() == WIFI_CONNECTED) store_fetch();
}

static void enter(void)
{
    list.sel = 0;
    installing[0] = 0;
    reload();
    fetch();
}

static void leave(void)
{
    free(items);
    free(status);
    items = NULL;
    status = NULL;
}

static bool busy(void) { return store_state() == STORE_BUSY; }

static void row(int i, int y, bool sel)
{
    const store_item_t *it = &items[i];
    int right = SCR_W - 12;
    bool now = busy() && store_job() == STORE_JOB_INSTALL && !strcmp(installing, it->id);
    if (now) {
        right -= 44;
        ui_progress(right, y + 6, 40, 6, store_progress(), C_ACC);
    } else if (status[i] == ST_INSTALLED) {
        right -= gfx_text_w(&font_s, T(S_STORE_INSTALLED));
        gfx_text(&font_s, right, y + 4, T(S_STORE_INSTALLED), C_OK);
    } else if (status[i] == ST_UPDATE) {
        int w = gfx_text_w(&font_s, T(S_STORE_UPDATE)) + 10;
        right -= w;
        gfx_rrect(right, y + 3, w, 14, 5, C_ACC);
        gfx_text(&font_s, right + 5, y + 4, T(S_STORE_UPDATE), C_BG);
    } else {
        char sz[16];
        fmt_size(sz, sizeof(sz), it->size);
        right -= gfx_text_w(&font_s, sz);
        gfx_text(&font_s, right, y + 4, sz, C_DIM);
    }
    gfx_icon(&icon_apps_s, 9, y + 5, sel ? C_ACC : (status[i] == ST_NEW ? C_LINE : C_ACC2));
    gfx_text_fit(&font_b, 40, y + 3, right - 46, store_name(it), C_TEXT);
    gfx_text_fit(&font_s, 40, y + 18, SCR_W - 52, store_desc(it), C_DIM);
}

static void draw(void)
{
    ui_bar(T(S_STORE_TITLE));
    if (n_items > 0) {
        list_draw(&list, row);
    } else {
        const char *t;
        if (busy()) t = T(S_STORE_LOADING);
        else if (error[0]) t = error;
        else if (n_items < 0) t = T(S_STORE_NEED_WIFI);
        else t = T(S_STORE_EMPTY);
        gfx_icon(&icon_apps, 12, 34, C_LINE);
        gfx_text_box(&font_m, 58, 32, SCR_W - 66, 5, t, C_TEXT);
    }
    if (busy() && store_job() == STORE_JOB_FETCH && n_items > 0) ui_hint(T(S_STORE_LOADING));
    else ui_hint(T(S_HINT_STORE));
}

static void key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if (e->code == K_CHAR && (e->ch == 'r' || e->ch == 'R')) {
        if (!busy()) { fetch(); if (wifi_mgr_state() != WIFI_CONNECTED) ui_toast(T(S_ERR_NO_INTERNET)); }
        ui_dirty();
        return;
    }
    if (n == NAV_OK && n_items > 0) {
        const store_item_t *it = &items[list.sel];
        if (status[list.sel] == ST_INSTALLED) { lapp_start(it->id); return; }
        if (busy()) return;
        snprintf(installing, sizeof(installing), "%s", it->id);
        store_install(it->id);
        ui_dirty();
        return;
    }
    if (list_nav(&list, n)) ui_dirty();
}

static void tick(void)
{
    store_state_t s = store_state();
    if (s == STORE_BUSY) { ui_dirty(); return; }
    if (s != STORE_DONE && s != STORE_ERROR) return;
    bool install = store_job() == STORE_JOB_INSTALL;
    char t[96];
    if (s == STORE_DONE && install && installing[0]) {
        app_info_t a;
        app_info(installing, &a);
        snprintf(t, sizeof(t), T(S_STORE_DONE), a.name);
        ui_toast(t);
    } else if (s == STORE_ERROR) {
        snprintf(error, sizeof(error), "%s", store_error());
        if (install || n_items > 0) ui_toast(error);
    }
    installing[0] = 0;
    store_ack();
    reload();
    ui_dirty();
}

const screen_t store_screen = {.enter = enter, .resume = reload, .leave = leave, .key = key, .tick = tick, .draw = draw};
