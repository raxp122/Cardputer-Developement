// sdapps.c - the apps on the microSD: one folder each in /sd/tessera/apps, with an app.json
// ({"name": "...", "description": "..."}). Starting them comes with the app engine
// (ROADMAP.md, phase 2): for now the list shows what is there.
#include "apps.h"
#include "i18n.h"
#include "sd.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define MAX_APPS 32

typedef struct {
    char dir[32];
    char name[32];
    char desc[64];
} sdapp_t;

static sdapp_t apps[MAX_APPS];
static int n_apps;
static bool no_sd;
static list_t list;

static bool is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

int sdapps_count(void)
{
    if (!sd_mount()) return -1;
    DIR *d = opendir(SD_APPS);
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    char path[300];
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", SD_APPS, e->d_name);
        if (is_dir(path)) n++;
    }
    closedir(d);
    return n;
}

static void load_manifest(sdapp_t *a)
{
    char path[300], buf[512];
    strlcpy(a->name, a->dir, sizeof(a->name));
    a->desc[0] = 0;
    snprintf(path, sizeof(path), "%s/%s/app.json", SD_APPS, a->dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    size_t r = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[r] = 0;
    json_get_str(buf, "name", a->name, sizeof(a->name));
    json_get_str(buf, "description", a->desc, sizeof(a->desc));
}

static void scan(void)
{
    n_apps = 0;
    no_sd = !sd_mount();
    if (no_sd) return;
    DIR *d = opendir(SD_APPS);
    if (!d) return;
    struct dirent *e;
    char path[300];
    while ((e = readdir(d)) && n_apps < MAX_APPS) {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof(apps[0].dir)) continue;
        snprintf(path, sizeof(path), "%s/%s", SD_APPS, e->d_name);
        if (!is_dir(path)) continue;
        snprintf(apps[n_apps].dir, sizeof(apps[0].dir), "%s", e->d_name);
        load_manifest(&apps[n_apps]);
        n_apps++;
    }
    closedir(d);
    // alphabetical
    for (int i = 1; i < n_apps; i++)
        for (int k = i; k > 0 && strcasecmp(apps[k].name, apps[k - 1].name) < 0; k--) {
            sdapp_t t = apps[k]; apps[k] = apps[k - 1]; apps[k - 1] = t;
        }
}

static void enter(void)
{
    scan();
    list_init(&list, n_apps, BODY_Y, 99, 33);
}

static void row(int i, int y, bool sel)
{
    gfx_icon(&icon_folder_s, 10, y + 5, sel ? C_ACC : C_DIM);
    gfx_text_fit(&font_b, 40, y + 3, SCR_W - 52, apps[i].name, C_TEXT);
    gfx_text_fit(&font_s, 40, y + 18, SCR_W - 52, apps[i].desc[0] ? apps[i].desc : apps[i].dir, C_DIM);
}

static void draw(void)
{
    ui_bar(T(S_APP_APPS));
    if (no_sd || !n_apps) {
        gfx_icon(no_sd ? &icon_folder : &icon_apps, 12, 34, C_LINE);
        gfx_text_box(&font_m, 58, 32, SCR_W - 66, 6, T(no_sd ? S_APPS_NO_SD : S_APPS_EMPTY), C_TEXT);
    } else {
        list_draw(&list, row);
    }
    ui_hint(T(S_HINT_LIST));
}

static void key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if (n == NAV_OK && n_apps) { ui_message(apps[list.sel].name, T(S_APPS_SOON)); return; }
    if (list_nav(&list, n)) ui_dirty();
}

static void tick(void)
{
    // a card inserted while the screen is open
    if (no_sd && sd_mount()) { enter(); ui_dirty(); }
}

const screen_t apps_screen = {.enter = enter, .key = key, .tick = tick, .draw = draw};
