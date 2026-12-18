// search.c - finds an app by name while typing (search_score in core.c): the best matches
// first, then in alphabetical order. ; . move, ok opens, backspace on an empty field closes.
#include "apps.h"
#include "appfs.h"
#include "i18n.h"
#include "launcher.h"
#include <stdio.h>
#include <string.h>

#define QMAX 24
static char query[QMAX + 1];
static char first[2];                       // what was typed on the home
static int found[APP_MAX + 16], n_found;
static list_t list;
static bool cursor_on;
static int blink;

static void filter(void)
{
    int score[APP_MAX + 16];
    n_found = 0;
    for (int i = 0; i < launcher_count() && n_found < (int)(sizeof(found) / sizeof(found[0])); i++) {
        int s = search_score(launcher_item(i)->name, query);
        if (!s) continue;
        // insertion by score; the same score keeps the alphabetical order
        int k = n_found++;
        while (k > 0 && score[k - 1] < s) { found[k] = found[k - 1]; score[k] = score[k - 1]; k--; }
        found[k] = i;
        score[k] = s;
    }
    list_init(&list, n_found, BODY_Y + 24, 78, 26);
    ui_dirty();
}

void search_open(const char *typed)
{
    snprintf(first, sizeof(first), "%s", typed ? typed : "");
    ui_push(&search_screen);
}

static void enter(void)
{
    launcher_refresh();
    snprintf(query, sizeof(query), "%s", first);
    cursor_on = true;
    blink = 0;
    filter();
}

static void row(int i, int y, bool sel)
{
    const launch_item_t *it = launcher_item(found[i]);
    launcher_tile(20, y + 13, 24, 7, it, sel ? 255 : 170, true);
    int right = SCR_W - 12;
    if (it->id) {
        right -= gfx_text_w(&font_s, "microSD") + 6;
        gfx_text(&font_s, right + 6, y + 7, "microSD", C_DIM);
    }
    gfx_text_fit(&font_b, 40, y + 6, right - 44, it->name, C_TEXT);
}

static void draw(void)
{
    ui_bar(T(S_SEARCH));
    // the field
    int y = BODY_Y;
    gfx_rrect(4, y, SCR_W - 8, 21, 6, C_PANEL);
    gfx_icon(&icon_search_s, 6, y, C_ACC);
    int x = 32;
    if (query[0]) x = gfx_text(&font_b, 32, y + 4, query, C_TEXT);
    else gfx_text(&font_s, 32, y + 5, T(S_SUB_SEARCH), C_DIM);
    if (cursor_on) gfx_rect(x + 1, y + 4, 2, 13, C_ACC);
    if (n_found) list_draw(&list, row);
    else gfx_text_center(&font_m, SCR_W / 2, y + 44, T(S_SEARCH_NONE), C_DIM);
    ui_hint(T(S_HINT_SEARCH));
}

static void open_sel(void)
{
    if (!n_found) return;
    int i = found[list.sel];
    ui_pop();          // the app opens over the home, which then shows it
    home_focus(i);
    launcher_open(i);
}

static void key(const key_ev_t *e)
{
    cursor_on = true;
    blink = 0;
    if (e->code == K_ENTER) { open_sel(); return; }
    if (e->code == K_ESC || (e->code == K_CHAR && e->ch == '`')) { ui_pop(); return; }
    if (e->code == K_BACKSPACE) {
        if (!query[0]) { ui_pop(); return; }
        query[strlen(query) - 1] = 0;
        filter();
        return;
    }
    nav_t n = key_nav(e);
    // ; and . choose (no app has them in its name); everything else is typed
    bool nav_key = e->code != K_CHAR || e->ch == ';' || e->ch == '.';
    if (nav_key && (n == NAV_UP || n == NAV_DOWN)) {
        if (list_nav(&list, n)) ui_dirty();
        return;
    }
    if (e->code == K_CHAR && e->ch >= ' ' && e->ch < 127 && strlen(query) < QMAX) {
        if (e->ch == ' ' && !query[0]) return;
        size_t l = strlen(query);
        query[l] = e->ch;
        query[l + 1] = 0;
        filter();
    }
}

static void tick(void)
{
    if (++blink >= 5) {   // 500 ms
        blink = 0;
        cursor_on = !cursor_on;
        ui_dirty();
    }
}

const screen_t search_screen = {.enter = enter, .key = key, .tick = tick, .draw = draw};
