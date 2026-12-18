// sim_main.c - the real interface code on the PC with fake hardware (stubs.c): every scene
// below is a sequence of keys from the home screen; each one is saved as <out>/<name>.ppm
// (run.sh converts them to PNG and writes a contact sheet).
#include "sim.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static uint16_t fb[SCR_W * SCR_H];
static const char *outdir = "tools/sim/out";

static void save(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s.ppm", outdir, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    fprintf(f, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (int i = 0; i < SCR_W * SCR_H; i++) {
        uint16_t v = (uint16_t)((fb[i] >> 8) | (fb[i] << 8));   // the framebuffer is byte-swapped
        uint8_t rgb[3] = {(uint8_t)((v >> 11) << 3), (uint8_t)(((v >> 5) & 63) << 2), (uint8_t)((v & 31) << 3)};
        rgb[0] |= rgb[0] >> 5; rgb[1] |= rgb[1] >> 6; rgb[2] |= rgb[2] >> 5;
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static void key_ev(key_ev_t e) { ui_key(&e); for (int i = 0; i < 3; i++) ui_tick(); }

// a printable character or a navigation key, typed as on the real keyboard
static void press(char c)
{
    for (int shift = 0; shift < 2; shift++)
        for (int k = 0; k < KBD_KEYS; k++) {
            key_ev_t e;
            if (key_translate(k, shift ? MOD_SHIFT : 0, &e) && e.code == K_CHAR && e.ch == c) { key_ev(e); return; }
        }
    fprintf(stderr, "no key for %c\n", c);
}
static void keys(const char *s) { while (*s) press(*s++); }
static void enter(void) { key_ev_t e; key_translate(41, 0, &e); key_ev(e); }
static void back(void) { key_ev_t e; key_translate(13, 0, &e); key_ev(e); }
// G0: back to the home, a second time back to its first app
static void home(void) { for (int i = 0; i < 2; i++) key_ev((key_ev_t){.code = K_HOME, .kid = 255}); }

static void shot(const char *name)
{
    for (int i = 0; i < 3; i++) ui_tick();
    ui_draw();
    save(name);
    printf("  %s\n", name);
}

static void reset_state(void)
{
    memset(&sim, 0, sizeof(sim));
    sim.bat_mv = 3930;
    sim.wifi = WIFI_CONNECTED;
    sim.sd = true;
    sim.ota = OTA_UP_TO_DATE;
    strcpy(sim.ota_latest, "0.1.12");
    const wifi_ap_t aps[] = {
        {"Casa-Fibra", -48, 3}, {"Casa-Fibra_EXT", -63, 3}, {"Hotspot del telefono", -66, 3},
        {"Ospiti", -71, 0}, {"TIM-28471937", -80, 3}, {"Vodafone-A1B2C3", -86, 4},
    };
    memcpy(sim.aps, aps, sizeof(aps));
    sim.n_aps = 6;
    memset(&g_set, 0, sizeof(g_set));
    g_set.brightness = 60;
    g_set.sleep_s = 60;
    g_set.wifi_on = 1;
    g_set.ota_auto = 1;
    strcpy(g_set.wifi_ssid, "Casa-Fibra");
    settings_apply_tz();
    home();
}

int main(int argc, char **argv)
{
    if (argc > 1) outdir = argv[1];
    mkdir(outdir, 0775);
    gfx_init(fb);
    memset(&g_set, 0, sizeof(g_set));
    ui_init(&home_screen);
    reset_state();

    shot("01_home_apps");
    press('/'); shot("02_home_wifi");
    sim.ota = OTA_AVAILABLE; strcpy(sim.ota_latest, "0.1.15");
    press('/'); shot("03_home_update_available");
    press('/'); press('/'); shot("04_home_info");

    reset_state();
    enter(); shot("05_apps_list");
    reset_state();
    sim.sd = false;
    enter(); shot("06_apps_no_sd");

    reset_state();
    press('/'); enter(); shot("07_wifi");
    press('.'); press('.'); press('.'); shot("08_wifi_select");
    enter(); keys("Segreta!23"); shot("09_wifi_password");
    key_ev((key_ev_t){.code = K_TAB}); shot("10_wifi_password_shown");
    enter(); shot("11_wifi_connecting");
    reset_state();
    sim.wifi = WIFI_NO_NETWORK; sim.wifi_failed = true; sim.scanning = true;
    press('/'); enter(); shot("12_wifi_failed");
    reset_state();
    press('/'); enter(); press('.'); enter(); shot("13_wifi_forget_confirm");

    reset_state();
    sim.ota = OTA_AVAILABLE; strcpy(sim.ota_latest, "0.1.15");
    press('/'); press('/'); enter(); shot("14_update_available");
    enter(); press('/'); shot("15_update_confirm");
    back();
    sim.ota = OTA_DOWNLOADING; sim.ota_prog = 42;
    shot("16_update_downloading");
    sim.ota = OTA_ERROR;
    shot("17_update_error");
    reset_state();
    sim.wifi = WIFI_NO_NETWORK; sim.ota = OTA_IDLE; strcpy(sim.ota_latest, "");
    press('/'); press('/'); enter(); shot("18_update_offline");

    reset_state();
    press(','); press(','); press(','); enter(); shot("19_settings");
    press('.'); shot("20_settings_brightness");
    press('/'); shot("21_settings_brightness_up");
    for (int i = 0; i < 9; i++) press('.');
    shot("22_settings_bottom");

    reset_state();
    press(','); press(','); enter(); shot("23_info");
    press('.'); press('.'); press('.'); press('.'); shot("24_info_scrolled");

    reset_state();
    press(','); enter();
    sim.held = (1ULL << KID_FN) | (1ULL << 39);
    { key_ev_t e; key_translate(39, MOD_FN, &e); key_ev(e); }
    shot("25_keytest");

    reset_state();
    g_set.lang = LANG_EN;
    shot("26_home_en");
    press('/'); press('/'); enter(); shot("27_update_en");
    reset_state();
    ui_toast("Aggiornamento 0.1.15 disponibile");
    shot("28_toast");
    reset_state();
    sim.bat_mv = 3550; sim.wifi = WIFI_OFF;
    shot("29_home_low_battery");

    reset_state();
    press(','); shot("30_home_grove");
    sim.n_grove = 0;
    enter(); shot("31_grove_empty");
    reset_state();
    sim.grove[0] = 0x44; sim.grove[1] = 0x62; sim.grove[2] = 0x76; sim.grove[3] = 0x10;
    sim.n_grove = 4;
    press(','); enter(); shot("32_grove_units");
    press('.'); enter(); shot("33_grove_detail");
    reset_state();
    sim.n_grove = -1;
    press(','); enter(); shot("34_grove_stuck");
    return 0;
}
