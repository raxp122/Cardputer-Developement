// info.c - system information: version, partition, memory, network, battery, microSD
#include "apps.h"
#include "board.h"
#include "i18n.h"
#include "ota.h"
#include "sd.h"
#include "wifi_mgr.h"
#include <stdio.h>

#define ROWS 13
static char val[ROWS][48];
static str_t lab[ROWS];
static int n_rows, top;
static uint32_t ticks;

static void add(str_t l, const char *v)
{
    if (n_rows >= ROWS) return;
    lab[n_rows] = l;
    snprintf(val[n_rows], sizeof(val[0]), "%s", v);
    n_rows++;
}

static void collect(void)
{
    sysinfo_t si;
    board_sysinfo(&si);
    char t[48], a[16], b[16];
    n_rows = 0;
    add(S_INFO_VERSION, si.version);
    snprintf(t, sizeof(t), "%s%s", si.slot, ota_pending_verify() ? " *" : "");
    add(S_INFO_SLOT, t);
    add(S_INFO_BUILD, si.build);
    fmt_size(a, sizeof(a), si.heap_free);
    fmt_size(b, sizeof(b), si.heap_largest);
    snprintf(t, sizeof(t), "%s (max %s)", a, b);
    add(S_INFO_HEAP, t);
    fmt_size(a, sizeof(a), si.heap_min);
    add(S_INFO_HEAP_MIN, a);
    snprintf(t, sizeof(t), "%u MB", (unsigned)si.flash_mb);
    add(S_INFO_FLASH, t);
    int mv = board_battery_mv(), pct = board_battery_pct();
    if (mv) snprintf(t, sizeof(t), "%d%%  %d.%02d V", pct < 0 ? 0 : pct, mv / 1000, (mv % 1000) / 10);
    else snprintf(t, sizeof(t), "-");
    add(S_INFO_BATTERY, t);
    uint64_t tot, fr;
    if (sd_mounted() && sd_space(&tot, &fr)) {
        fmt_size(a, sizeof(a), fr);
        fmt_size(b, sizeof(b), tot);
        snprintf(t, sizeof(t), T(S_INFO_FREE), a, b);
        add(S_INFO_SD, t);
    } else {
        add(S_INFO_SD, T(S_INFO_NONE));
    }
    add(S_INFO_IP, wifi_mgr_ip()[0] ? wifi_mgr_ip() : "-");
    add(S_INFO_MAC, si.mac);
    unsigned u = si.uptime_s;
    snprintf(t, sizeof(t), "%uh %02um %02us", u / 3600, (u / 60) % 60, u % 60);
    add(S_INFO_UPTIME, t);
    add(S_INFO_RESET, si.reset);
    snprintf(t, sizeof(t), "ESP-IDF %s", si.idf);
    add(S_INFO_VERSION, t);
    lab[n_rows - 1] = S_COUNT;   // no label: the line is self-explaining
}

static void enter(void) { top = 0; ticks = 0; sd_mount(); collect(); }

#define ROW_H 13
#define VIS ((HINT_Y - BODY_Y - 2) / ROW_H)

static void draw(void)
{
    ui_bar(T(S_APP_INFO));
    for (int i = top; i < n_rows && i < top + VIS; i++) {
        int y = BODY_Y + (i - top) * ROW_H;
        if (lab[i] != S_COUNT) gfx_text(&font_s, 8, y, T(lab[i]), C_DIM);
        gfx_text_fit(&font_s, lab[i] != S_COUNT ? 92 : 8, y, SCR_W - 100, val[i], C_TEXT);
    }
    if (n_rows > VIS) {
        int th = 99 * VIS / n_rows, ty = BODY_Y + (99 - th) * top / (n_rows - VIS);
        gfx_rect(SCR_W - 3, BODY_Y, 2, 99, C_PANEL);
        gfx_rect(SCR_W - 3, ty, 2, th, C_DIM);
    }
    ui_hint(T(S_HINT_INFO));
}

static void key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (n == NAV_BACK) { ui_pop(); return; }
    if (n == NAV_UP && top > 0) top--;
    else if (n == NAV_DOWN && top < n_rows - VIS) top++;
    else return;
    ui_dirty();
}

static void tick(void)
{
    if (++ticks % 10) return;   // every second
    collect();
    ui_dirty();
}

const screen_t info_screen = {.enter = enter, .key = key, .tick = tick, .draw = draw};
