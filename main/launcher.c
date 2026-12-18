// launcher.c - the built-in apps and the apps on the microSD as one list (launcher.h).
#include "launcher.h"
#include "appfs.h"
#include "apps.h"
#include "i18n.h"
#include "lapp.h"
#include "ota.h"
#include "settings.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    str_t name;
    const icon_t *big, *small;
    color_t color;
    const screen_t *scr;
} builtin_t;

static const builtin_t BUILTIN[] = {
    {S_APP_APPS, &icon_apps, &icon_apps_s, C_ACC, &apps_screen},
    {S_APP_WIFI, &icon_wifi, &icon_wifi_s, RGB(66, 133, 244), &wifi_screen},
    {S_APP_UPDATE, &icon_update, &icon_update_s, RGB(62, 182, 106), &update_screen},
    {S_APP_SETTINGS, &icon_gear, &icon_gear_s, RGB(120, 124, 140), &settings_screen},
    {S_APP_INFO, &icon_info, &icon_info_s, C_ACC2, &info_screen},
    {S_APP_KEYS, &icon_keys, &icon_keys_s, RGB(170, 110, 240), &keys_screen},
    {S_APP_GROVE, &icon_grove, &icon_grove_s, RGB(230, 180, 40), &grove_screen},
};
#define N_BUILTIN ((int)(sizeof(BUILTIN) / sizeof(BUILTIN[0])))

// the colours of the apps on the microSD, chosen by their id
static const color_t SD_COLORS[] = {
    RGB(236, 92, 120), RGB(90, 170, 250), RGB(80, 196, 140), RGB(250, 150, 60),
    RGB(160, 120, 240), RGB(40, 190, 200), RGB(220, 190, 60), RGB(200, 110, 200),
};

static struct { char id[25]; char name[32]; } sd[APP_MAX];
static int n_sd = -1;                       // -1: no microSD
static launch_item_t items[N_BUILTIN + APP_MAX];
static int n_items;
static int seen_gen = -1, seen_lang = -1, seen_sd = -2;

static color_t color_of(const char *id)
{
    uint32_t h = 2166136261u;   // FNV-1a
    for (; *id; id++) h = (h ^ (uint8_t)*id) * 16777619u;
    return SD_COLORS[h % (sizeof(SD_COLORS) / sizeof(SD_COLORS[0]))];
}

static void build(void)
{
    n_items = 0;
    for (int i = 0; i < N_BUILTIN; i++) {
        const builtin_t *b = &BUILTIN[i];
        items[n_items++] = (launch_item_t){T(b->name), b->big, b->small, b->color, b->scr, NULL};
    }
    for (int i = 0; i < n_sd; i++)
        items[n_items++] = (launch_item_t){sd[i].name, NULL, NULL, color_of(sd[i].id), NULL, sd[i].id};
    // insertion sort: a few dozen names
    for (int i = 1; i < n_items; i++)
        for (int k = i; k > 0 && name_cmp(items[k].name, items[k - 1].name) < 0; k--) {
            launch_item_t t = items[k]; items[k] = items[k - 1]; items[k - 1] = t;
        }
}

bool launcher_refresh(void)
{
    int count = app_count();   // cheap: folders only
    int has_sd = count >= 0;
    if (app_generation() == seen_gen && g_set.lang == seen_lang && has_sd == seen_sd &&
        count == (n_sd < 0 ? -1 : n_sd) && n_items)
        return false;
    seen_gen = app_generation();
    seen_lang = g_set.lang;
    seen_sd = has_sd;
    n_sd = -1;
    if (has_sd) {
        app_info_t *list = malloc(sizeof(app_info_t) * APP_MAX);   // only while reading
        if (list) {
            n_sd = app_list(list, APP_MAX);
            for (int i = 0; i < n_sd; i++) {
                snprintf(sd[i].id, sizeof(sd[i].id), "%s", list[i].id);
                snprintf(sd[i].name, sizeof(sd[i].name), "%s", list[i].name);
            }
            free(list);
        }
    }
    build();
    return true;
}

int launcher_count(void) { return n_items; }
const launch_item_t *launcher_item(int i) { return i >= 0 && i < n_items ? &items[i] : NULL; }

int launcher_find(const char *id, const screen_t *scr)
{
    for (int i = 0; i < n_items; i++) {
        if (scr && items[i].scr == scr) return i;
        if (id && items[i].id && !strcmp(items[i].id, id)) return i;
    }
    return -1;
}

void launcher_open(int i)
{
    const launch_item_t *it = launcher_item(i);
    if (!it) return;
    if (it->scr) ui_push(it->scr);
    else lapp_start(it->id);
}

void launcher_subtitle(int i, char *out, size_t n)
{
    const launch_item_t *it = launcher_item(i);
    out[0] = 0;
    if (!it) return;
    if (it->id) {
        // the description, read from the microSD once for the app shown
        static char desc_id[25], desc[72];
        if (strcmp(desc_id, it->id)) {
            app_info_t a;
            snprintf(desc_id, sizeof(desc_id), "%s", it->id);
            desc[0] = 0;
            if (app_info(it->id, &a)) snprintf(desc, sizeof(desc), "%s", a.desc);
        }
        snprintf(out, n, "%s", desc[0] ? desc : T(S_SUB_SD_APP));
        return;
    }
    const screen_t *s = it->scr;
    if (s == &apps_screen) {
        if (n_sd < 0) snprintf(out, n, "%s", T(S_SUB_NO_SD));
        else snprintf(out, n, T(S_SUB_APPS_N), n_sd);
    } else if (s == &wifi_screen) {
        wifi_state_t w = wifi_mgr_state();
        if (w == WIFI_CONNECTED) snprintf(out, n, "%s", g_set.wifi_ssid);
        else if (w == WIFI_CONNECTING) snprintf(out, n, "%s", T(S_WIFI_CONNECTING));
        else if (w == WIFI_OFF) snprintf(out, n, "%s", T(S_OFF));
        else snprintf(out, n, "%s", T(S_SUB_NOT_CONNECTED));
    } else if (s == &update_screen) {
        if (ota_state() == OTA_AVAILABLE) snprintf(out, n, T(S_SUB_UPDATE_NEW), ota_latest());
        else snprintf(out, n, T(S_SUB_VERSION), ota_current());
    } else if (s == &settings_screen) {
        snprintf(out, n, "%s", T(S_SUB_SETTINGS));
    } else if (s == &info_screen) {
        snprintf(out, n, "%s", T(S_SUB_INFO));
    } else if (s == &keys_screen) {
        snprintf(out, n, "%s", T(S_SUB_KEYS));
    } else if (s == &grove_screen) {
        snprintf(out, n, "%s", T(S_SUB_GROVE));
    }
}

// the first letter of a name, in capitals (Latin-1 included), as UTF-8
static void initial(const char *name, char out[5])
{
    const char *p = name;
    uint32_t c = utf8_next(&p);
    if (c >= 'a' && c <= 'z') c -= 32;
    else if (c >= 0xE0 && c <= 0xFE && c != 0xF7) c -= 32;
    if (c < 0x80) { out[0] = (char)c; out[1] = 0; }
    else if (c < 0x800) { out[0] = (char)(0xC0 | (c >> 6)); out[1] = (char)(0x80 | (c & 0x3F)); out[2] = 0; }
    else { memcpy(out, name, (size_t)(p - name) < 4 ? (size_t)(p - name) : 4); out[p - name < 4 ? p - name : 4] = 0; }
}

void launcher_tile(int cx, int cy, int size, int r, const launch_item_t *it, int bright, bool with_icon)
{
    gfx_rrect(cx - size / 2, cy - size / 2, size, size, r, gfx_mix(C_BG, it->color, bright));
    if (!with_icon) return;
    color_t fg = gfx_mix(C_BG, C_TEXT, bright);
    const icon_t *ic = size >= 50 ? it->big : it->small;
    if (ic) {
        gfx_icon(ic, cx - ic->w / 2, cy - ic->h / 2, fg);
        return;
    }
    char ini[5];
    initial(it->name, ini);
    const font_t *f = size >= 50 ? &font_xl : size >= 30 ? &font_l : &font_b;
    gfx_text_center(f, cx, cy - f->height / 2 + 1, ini, fg);
}
