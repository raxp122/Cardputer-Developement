// stubs.c - fake hardware for the simulator: board, keyboard, Wi-Fi, OTA, microSD, settings.
// The scenes in sim_main.c set the fake state through `sim`.
#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

settings_t g_set;
const tzone_t TZONES[] = {
    {"Europe/Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"UTC", "UTC0"},
};
const int TZONES_N = 2;

sim_state_t sim;

void settings_load(void) {}
void settings_save(void) {}
void settings_reset(void) {}
void settings_apply_tz(void) { setenv("TZ", TZONES[g_set.tz].tz, 1); tzset(); }

void board_backlight(int pct) { (void)pct; }
int board_battery_mv(void) { return sim.bat_mv; }
int board_battery_pct(void) { return sim.bat_mv ? battery_pct(sim.bat_mv) : -1; }
uint32_t board_ms(void) { return 1000; }
void board_sysinfo(sysinfo_t *si)
{
    memset(si, 0, sizeof(*si));
    strcpy(si->version, "0.1.12");
    strcpy(si->idf, "v5.4.2");
    strcpy(si->build, "Dec 17 2026");
    strcpy(si->slot, "ota_1");
    strcpy(si->mac, "48:27:E2:1A:2B:3C");
    si->heap_free = 151 * 1024;
    si->heap_min = 118 * 1024;
    si->heap_largest = 96 * 1024;
    si->flash_mb = 8;
    si->uptime_s = 3 * 3600 + 25 * 60 + 7;
    si->reset = "software";
}

uint64_t kbd_held(void) { return sim.held; }

wifi_state_t wifi_mgr_state(void) { return sim.wifi; }
bool wifi_mgr_conn_failed(void) { return sim.wifi_failed; }
const char *wifi_mgr_ip(void) { return sim.wifi == WIFI_CONNECTED ? "192.168.1.42" : ""; }
int wifi_mgr_rssi(void) { return -58; }
void wifi_mgr_apply(void) {}
bool wifi_mgr_connect(const char *s, const char *p)
{
    (void)p;
    snprintf(g_set.wifi_ssid, sizeof(g_set.wifi_ssid), "%s", s);
    sim.wifi = WIFI_CONNECTING;
    return true;
}
void wifi_mgr_forget(void) { g_set.wifi_ssid[0] = 0; }
void wifi_mgr_reconnect(void) {}
void wifi_mgr_scan_start(void) {}
bool wifi_mgr_scan_busy(void) { return sim.scanning; }
uint32_t wifi_mgr_scan_gen(void) { return (uint32_t)sim.n_aps; }
int wifi_mgr_scan_results(wifi_ap_t *out, int max)
{
    int n = sim.n_aps < max ? sim.n_aps : max;
    memcpy(out, sim.aps, n * sizeof(wifi_ap_t));
    return n;
}
bool wifi_mgr_time_synced(void) { return true; }

void ota_mark_valid(void) {}
bool ota_pending_verify(void) { return false; }
void ota_check(void) {}
void ota_install(void) {}
void ota_install_sd(void) {}
void ota_auto_start(void) {}
ota_state_t ota_state(void) { return sim.ota; }
int ota_progress(void) { return sim.ota_prog; }
const char *ota_current(void) { return "0.1.12"; }
const char *ota_latest(void) { return sim.ota_latest; }
const char *ota_error(void) { return T(S_ERR_GITHUB); }
const char *ota_running_slot(void) { return "ota_1"; }

bool sd_mount(void) { return sim.sd; }
bool sd_mounted(void) { return sim.sd; }
void sd_unmount(void) {}
bool sd_space(uint64_t *t, uint64_t *f)
{
    if (!sim.sd) return false;
    *t = 30ULL * 1024 * 1024 * 1024;
    *f = 28ULL * 1024 * 1024 * 1024 + 512ULL * 1024 * 1024;
    return true;
}

bool grove_open(void) { return true; }
void grove_close(void) {}
int grove_scan(uint8_t *found, int max)
{
    int n = sim.n_grove < max ? sim.n_grove : max;
    if (n > 0) memcpy(found, sim.grove, n);
    return n;
}
bool grove_write(uint8_t a, const uint8_t *d, size_t l) { (void)a; (void)d; (void)l; return false; }
bool grove_read(uint8_t a, uint8_t *d, size_t l) { (void)a; (void)d; (void)l; return false; }
bool grove_write_read(uint8_t a, const uint8_t *w, size_t wl, uint8_t *r, size_t rl)
{
    (void)a; (void)w; (void)wl; (void)r; (void)rl;
    return false;
}
