// sdapps.c - the apps on the microSD (appfs.h): the first row opens the catalogue, the others
// start an app (lapp.c). fn + del removes the selected app with its data.
#include "apps.h"
#include "appfs.h"
#include "i18n.h"
#include "lapp.h"
#include "sd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static app_info_t *apps;   // only while the screen is open
static int n_apps;
static bool no_sd;
static list_t list;

int sdapps_count(void) { return app_count(); }

static void scan(void)
{
    if (!apps) apps = malloc(sizeof(app_info_t) * APP_MAX);
    n_apps = apps ? app_list(apps, APP_MAX) : 0;
    no_sd = n_apps < 0;
    if (no_sd) n_apps = 0;
    int sel = list.sel;
    list_init(&list, no_sd ? 0 : n_apps + 1, BODY_Y, 99, 33);   // + the catalogue row
    if (sel < list.n) list.sel = sel;
}

static void enter(void)
{
    list.sel = 0;
    scan();
}

static void resume(void) { scan(); }   // an app installed or removed meanwhile

static void leave(void)
{
    free(apps);
    apps = NULL;
}

static void row(int i, int y, bool sel)
{
    if (i == 0) {
        gfx_icon(&icon_store_s, 9, y + 5, sel ? C_ACC : C_ACC2);
        gfx_text_fit(&font_b, 40, y + 3, SCR_W - 52, T(S_STORE), C_TEXT);
        gfx_text_fit(&font_s, 40, y + 18, SCR_W - 52, T(S_STORE_SUB), C_DIM);
        return;
    }
    const app_info_t *a = &apps[i - 1];
    // a tile with the initial of the app
    color_t c = sel ? C_ACC : C_PANEL;
    gfx_rrect(9, y + 5, 22, 22, 6, c);
    char ini[5] = {0};
    const char *p = a->name;
    utf8_next(&p);
    memcpy(ini, a->name, p - a->name < 4 ? (size_t)(p - a->name) : 4);
    if (ini[0] >= 'a' && ini[0] <= 'z') ini[0] -= 32;
    gfx_text_center(&font_b, 20, y + 10, ini, sel ? C_BG : C_TEXT);
    int right = SCR_W - 12;
    if (a->version[0]) {
        right -= gfx_text_w(&font_s, a->version) + 6;
        gfx_text(&font_s, right + 6, y + 5, a->version, C_DIM);
    }
    gfx_text_fit(&font_b, 40, y + 3, right - 40, a->name, C_TEXT);
    gfx_text_fit(&font_s, 40, y + 18, SCR_W - 52, a->desc[0] ? a->desc : a->id, C_DIM);
}

static void draw(void)
{
    ui_bar(T(S_APP_APPS));
    if (no_sd) {
        gfx_icon(&icon_folder, 12, 34, C_LINE);
        gfx_text_box(&font_m, 58, 32, SCR_W - 66, 6, T(S_APPS_NO_SD), C_TEXT);
    } else {
        list_draw(&list, row);
        if (!n_apps) gfx_text_box(&font_s, 40, BODY_Y + 40, SCR_W - 52, 4, T(S_APPS_EMPTY), C_DIM);
    }
    ui_hint(T(n_apps ? S_HINT_APPS : S_HINT_LIST));
}

static char removing[25];

static void remove_yes(void)
{
    app_info_t a;
    app_info(removing, &a);
    char t[64];
    snprintf(t, sizeof(t), T(S_APP_REMOVED), a.name);
    if (app_remove(removing)) ui_toast(t);
    else ui_toast(T(S_STORE_ERR_SD));
    scan();
}

static void key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if (no_sd) return;
    if (n == NAV_OK) {
        if (list.sel == 0) ui_push(&store_screen);
        else lapp_start(apps[list.sel - 1].id);
        return;
    }
    if (e->code == K_DELETE && list.sel > 0) {
        const app_info_t *a = &apps[list.sel - 1];
        snprintf(removing, sizeof(removing), "%s", a->id);
        char q[96];
        snprintf(q, sizeof(q), T(S_APP_REMOVE_Q), a->name);
        ui_confirm(q, remove_yes);
        return;
    }
    if (list_nav(&list, n)) ui_dirty();
}

static void tick(void)
{
    // a card inserted while the screen is open
    if (no_sd && sd_mount()) { scan(); ui_dirty(); }
}

const screen_t apps_screen = {.enter = enter, .resume = resume, .leave = leave, .key = key, .tick = tick, .draw = draw};
