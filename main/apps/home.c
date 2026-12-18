// home.c - the launcher: a carousel with the search first, then every app (built-in and on the
// microSD, launcher.c) in alphabetical order. , / (or fn + arrows) move, ok opens, a letter or a
// digit starts the search with it.
#include "apps.h"
#include "i18n.h"
#include "launcher.h"
#include "ota.h"
#include "sd.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <string.h>

static int sel;           // 0 = search, then the apps of launcher.c (sel - 1)
static int sig = -1;      // what the subtitles depend on

static int signature(void) { return (wifi_mgr_state() * 16 + ota_state()) * 2 + sd_mounted(); }

static int count(void) { return launcher_count() + 1; }

static launch_item_t search_item(void)
{
    return (launch_item_t){T(S_SEARCH), &icon_search, &icon_search_s, RGB(96, 100, 118), NULL, NULL};
}

static launch_item_t item(int i)
{
    if (i == 0) return search_item();
    return *launcher_item(i - 1);
}

// reads the apps again, keeping the same app selected
static void refresh(void)
{
    const launch_item_t *cur = sel > 0 ? launcher_item(sel - 1) : NULL;
    char id[25] = "";
    const screen_t *scr = cur ? cur->scr : NULL;
    if (cur && cur->id) snprintf(id, sizeof(id), "%s", cur->id);
    if (!launcher_refresh()) return;
    if (cur) {
        int i = launcher_find(id[0] ? id : NULL, scr);
        sel = i >= 0 ? i + 1 : (sel < count() ? sel : 0);
    }
    ui_dirty();
}

void home_focus(int i) { sel = i + 1; }

static void enter(void)
{
    sig = signature();
    refresh();
}

static void tick(void)
{
    int s = signature();
    if (s == sig) return;
    if ((s & 1) != (sig & 1)) refresh();   // microSD inserted or removed
    sig = s;
    ui_dirty();
}

static void draw(void)
{
    ui_bar("TesseraOS");
    const int cy = 52, n = count();
    // far neighbours, near neighbours, then the selected app on top
    for (int d = 2; d >= 1; d--) {
        if (n <= d) continue;
        for (int s = -1; s <= 1; s += 2) {
            launch_item_t it = item(((sel + s * d) % n + n) % n);
            if (d == 2) launcher_tile(120 + s * 106, cy, 26, 7, &it, 70, false);
            else launcher_tile(120 + s * 62, cy, 40, 10, &it, 140, true);
        }
    }
    launch_item_t it = item(sel);
    launcher_tile(120, cy, 60, 15, &it, 255, true);
    if (gfx_text_w(&font_l, it.name) > SCR_W - 20) gfx_text_fit(&font_l, 10, 86, SCR_W - 20, it.name, C_TEXT);
    else gfx_text_center(&font_l, 120, 86, it.name, C_TEXT);
    char sub[80];
    if (sel == 0) snprintf(sub, sizeof(sub), "%s", T(S_SUB_SEARCH));
    else launcher_subtitle(sel - 1, sub, sizeof(sub));
    int w = gfx_text_w(&font_s, sub);
    if (w > SCR_W - 20) gfx_text_fit(&font_s, 10, 106, SCR_W - 20, sub, C_DIM);
    else gfx_text_center(&font_s, 120, 106, sub, C_DIM);
    // position dots, closer together when there are many apps
    int step = n * 8 <= SCR_W - 30 ? 8 : (SCR_W - 30) / n;
    int dx = 120 - (n - 1) * step / 2;
    for (int i = 0; i < n; i++)
        gfx_circle(dx + i * step, 124, i == sel ? 2 : 1, i == sel ? C_ACC : C_LINE);
}

static void key(const key_ev_t *e)
{
    nav_t nv = key_nav(e);
    int n = count();
    if (nv == NAV_LEFT || nv == NAV_UP) sel = (sel + n - 1) % n;
    else if (nv == NAV_RIGHT || nv == NAV_DOWN) sel = (sel + 1) % n;
    else if (nv == NAV_OK) {
        if (sel == 0) search_open(NULL);
        else launcher_open(sel - 1);
        return;
    } else if (nv == NAV_HOME) sel = 0;   // G0 on the home: back to the search
    else if (e->code == K_CHAR && e->ch > ' ' && e->ch < 127) {
        char s[2] = {e->ch, 0};
        search_open(s);
        return;
    } else return;
    ui_dirty();
}

const screen_t home_screen = {.enter = enter, .resume = enter, .key = key, .tick = tick, .draw = draw};
