// update.c - firmware updates: the latest GitHub release over Wi-Fi, or update.bin on the microSD
#include "apps.h"
#include "i18n.h"
#include "ota.h"
#include "sd.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <sys/stat.h>

static list_t list;
static bool sd_file;
static int last_state = -1, last_prog = -1;

static int rows(void) { return sd_file ? 2 : 1; }

static void enter(void)
{
    struct stat st;
    sd_file = sd_mount() && stat(OTA_SD_FILE, &st) == 0;
    list_init(&list, rows(), 86, 36, 18);
    if (ota_state() == OTA_IDLE && wifi_mgr_state() == WIFI_CONNECTED) ota_check();
}

static void row(int i, int y, bool sel)
{
    (void)sel;
    char t[64];
    if (i == 0) {
        if (ota_state() == OTA_AVAILABLE) snprintf(t, sizeof(t), T(S_UPD_INSTALL), ota_latest());
        else snprintf(t, sizeof(t), "%s", T(S_UPD_CHECK));
    } else {
        snprintf(t, sizeof(t), "%s", T(S_UPD_FROM_SD));
    }
    gfx_text_fit(&font_m, 10, y + 2, SCR_W - 24, t, i == 0 && ota_state() == OTA_AVAILABLE ? C_ACC : C_TEXT);
}

static void draw(void)
{
    ui_bar(T(S_APP_UPDATE));
    char t[80];
    gfx_text(&font_s, 10, BODY_Y + 1, T(S_UPD_CURRENT), C_DIM);
    snprintf(t, sizeof(t), "%s  (%s)", ota_current(), ota_running_slot());
    gfx_text(&font_b, 80, BODY_Y, t, C_TEXT);
    gfx_text(&font_s, 10, BODY_Y + 17, T(S_UPD_LATEST), C_DIM);
    gfx_text(&font_b, 80, BODY_Y + 16, ota_latest()[0] ? ota_latest() : "-", C_TEXT);

    int y = BODY_Y + 36;
    ota_state_t s = ota_state();
    switch (s) {
    case OTA_CHECKING: gfx_text(&font_m, 10, y, T(S_UPD_CHECKING), C_DIM); break;
    case OTA_UP_TO_DATE: gfx_text(&font_m, 10, y, T(S_UPD_UPTODATE), C_OK); break;
    case OTA_AVAILABLE:
        snprintf(t, sizeof(t), T(S_UPD_AVAILABLE), ota_latest());
        gfx_text(&font_m, 10, y, t, C_ACC);
        break;
    case OTA_DOWNLOADING:
        snprintf(t, sizeof(t), T(S_UPD_DOWNLOADING), ota_progress());
        gfx_text(&font_m, 10, y, t, C_TEXT);
        ui_progress(10, y + 22, SCR_W - 20, 10, ota_progress(), C_ACC);
        break;
    case OTA_DONE:
        gfx_text(&font_m, 10, y, T(S_UPD_DONE), C_OK);
        ui_progress(10, y + 22, SCR_W - 20, 10, 100, C_OK);
        break;
    case OTA_ERROR: gfx_text_box(&font_m, 10, y, SCR_W - 20, 2, ota_error(), C_ERR); break;
    default:
        if (wifi_mgr_state() != WIFI_CONNECTED) gfx_text_box(&font_m, 10, y, SCR_W - 20, 2, T(S_UPD_NEED_WIFI), C_DIM);
    }
    if (s != OTA_DOWNLOADING && s != OTA_DONE) list_draw(&list, row);
    ui_hint(T(S_HINT_UPDATE));
}

static void install(void) { ota_install(); ui_dirty(); }
static void install_sd(void) { ota_install_sd(); ui_dirty(); }

static void key(const key_ev_t *e)
{
    ota_state_t s = ota_state();
    if (s == OTA_DOWNLOADING || s == OTA_DONE) return;   // nothing to do but wait
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if (n == NAV_OK) {
        char q[128];
        if (list.sel == 1) {
            ui_confirm(T(S_UPD_SD_CONFIRM), install_sd);
        } else if (s == OTA_AVAILABLE) {
            snprintf(q, sizeof(q), T(S_UPD_CONFIRM), ota_latest());
            ui_confirm(q, install);
        } else if (wifi_mgr_state() != WIFI_CONNECTED) {
            ui_push(&wifi_screen);
        } else {
            ota_check();
            ui_dirty();
        }
        return;
    }
    if (list_nav(&list, n)) ui_dirty();
}

static void tick(void)
{
    int s = ota_state(), p = ota_progress();
    if (s != last_state || p != last_prog) { last_state = s; last_prog = p; ui_dirty(); }
}

const screen_t update_screen = {.enter = enter, .resume = enter, .key = key, .tick = tick, .draw = draw};
