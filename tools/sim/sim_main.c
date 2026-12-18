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
    if (ui_needs_draw()) ui_draw();   // a screen that changed while drawing (an app error)
    save(name);
    printf("  %s\n", name);
}

// time goes on: the main loop every 10 ms, the ticks every 100 ms (Lua apps, timers)
static void run_ms(int ms)
{
    for (int t = 0; t < ms; t += 10) {
        sim.now += 10;
        ui_frame(sim.now);
        if (sim.now % 100 == 0) ui_tick();
    }
}
static void code(int c) { key_ev((key_ev_t){.code = (uint8_t)c, .kid = 0}); }
// from the home: type the name of an app in the search and open it
static void open_app(const char *name) { home(); keys(name); enter(); }

// an app that breaks while drawing, for the error message
static void broken_app(void)
{
    mkdir(SD_APPS "/broken", 0775);
    FILE *f = fopen(SD_APPS "/broken/app.json", "w");
    fprintf(f, "{\"name\": \"Broken\", \"name_it\": \"Rotta\", \"version\": \"0.1\"}\n");
    fclose(f);
    f = fopen(SD_APPS "/broken/main.lua", "w");
    fprintf(f, "local player\nfunction draw()\n  gfx.text(8, 8, 'Ciao')\n  gfx.text(8, 30, player.name)\nend\n");
    fclose(f);
}

static void reset_state(void)
{
    uint32_t now = sim.now;
    memset(&sim, 0, sizeof(sim));
    sim.now = now + 1000;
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

    // the home: the search, then the apps in alphabetical order (Aggiornamenti, App, ... Wi-Fi)
    shot("01_home_search");
    press(','); shot("02_home_wifi");
    sim.ota = OTA_AVAILABLE; strcpy(sim.ota_latest, "0.1.15");
    press('/'); press('/'); shot("03_home_update_available");
    press('/'); press('/'); press('/'); shot("04_home_info");

    reset_state();
    open_app("App"); shot("05_apps_list");
    reset_state();
    sim.sd = false;
    open_app("App"); shot("06_apps_no_sd");

    reset_state();
    open_app("Wi-Fi"); shot("07_wifi");
    press('.'); press('.'); press('.'); shot("08_wifi_select");
    enter(); keys("Segreta!23"); shot("09_wifi_password");
    key_ev((key_ev_t){.code = K_TAB}); shot("10_wifi_password_shown");
    enter(); shot("11_wifi_connecting");
    reset_state();
    sim.wifi = WIFI_NO_NETWORK; sim.wifi_failed = true; sim.scanning = true;
    open_app("Wi-Fi"); shot("12_wifi_failed");
    reset_state();
    open_app("Wi-Fi"); press('.'); enter(); shot("13_wifi_forget_confirm");

    reset_state();
    sim.ota = OTA_AVAILABLE; strcpy(sim.ota_latest, "0.1.15");
    open_app("Aggiornamenti"); shot("14_update_available");
    enter(); press('/'); shot("15_update_confirm");
    back();
    sim.ota = OTA_DOWNLOADING; sim.ota_prog = 42;
    shot("16_update_downloading");
    sim.ota = OTA_ERROR;
    shot("17_update_error");
    reset_state();
    sim.wifi = WIFI_NO_NETWORK; sim.ota = OTA_IDLE; strcpy(sim.ota_latest, "");
    open_app("Aggiornamenti"); shot("18_update_offline");

    reset_state();
    open_app("Impostazioni"); shot("19_settings");
    press('.'); shot("20_settings_brightness");
    press('/'); shot("21_settings_brightness_up");
    for (int i = 0; i < 9; i++) press('.');
    shot("22_settings_bottom");

    reset_state();
    open_app("Info"); shot("23_info");
    press('.'); press('.'); press('.'); press('.'); shot("24_info_scrolled");

    reset_state();
    open_app("Test tastiera");
    sim.held = (1ULL << KID_FN) | (1ULL << 39);
    { key_ev_t e; key_translate(39, MOD_FN, &e); key_ev(e); }
    shot("25_keytest");

    reset_state();
    g_set.lang = LANG_EN;
    shot("26_home_en");
    open_app("Updates"); shot("27_update_en");
    reset_state();
    ui_toast("Aggiornamento 0.1.15 disponibile");
    shot("28_toast");
    reset_state();
    sim.bat_mv = 3550; sim.wifi = WIFI_OFF;
    shot("29_home_low_battery");

    reset_state();
    press(','); press(','); press(','); shot("30_home_grove");
    sim.n_grove = 0;
    enter(); shot("31_grove_empty");
    reset_state();
    sim.grove[0] = 0x44; sim.grove[1] = 0x62; sim.grove[2] = 0x76; sim.grove[3] = 0x10;
    sim.n_grove = 4;
    open_app("Porta Grove"); shot("32_grove_units");
    press('.'); enter(); shot("33_grove_detail");
    reset_state();
    sim.n_grove = -1;
    open_app("Porta Grove"); shot("34_grove_stuck");

    /* ---- apps on the microSD: catalogue, Lua engine, the first apps ---- */
    reset_state();
    sim.wifi = WIFI_NO_NETWORK;
    open_app("App"); enter(); shot("35_store_no_wifi");
    reset_state();
    open_app("App"); enter(); shot("36_store_list");
    enter(); shot("37_store_installed");
    for (int i = 0; i < 4; i++) { press('.'); enter(); }
    press(','); press(','); press(','); shot("38_store_all_installed");
    back(); shot("39_apps_installed");
    // Snake (installed apps are sorted by name: 2048, Calcolatrice, Cronometro, Dadi, Serpente)
    for (int i = 0; i < 5; i++) press('.');
    enter(); shot("40_snake_ready");
    press('/'); run_ms(1720); press('.'); run_ms(1290); press(','); run_ms(1100); press(';'); run_ms(400);
    shot("41_snake_running");
    run_ms(8000); shot("42_snake_over");
    // the apps of the microSD are on the home too, and the search finds them
    home(); for (int i = 0; i < 6; i++) press('/');   // 2048, Aggiornamenti, App, Calcolatrice, Cronometro, Dadi
    shot("69_home_sd_app");
    home(); press('c'); shot("70_search");
    keys("ro"); shot("71_search_typed");
    keys("xyz"); shot("72_search_none");
    // 2048
    open_app("2048");
    press('/'); press('.'); press(','); press('.'); press('/'); press('.'); press(';'); press(',');
    run_ms(100); shot("43_2048");
    // Calculator
    open_app("Calcolatrice");
    keys("2*(3+4)^2"); enter();
    keys("sqrt(2)"); enter();
    keys("1/3+ans"); enter();
    keys("10/4,5"); shot("44_calc");
    // Stopwatch and timer
    open_app("Cronometro");
    enter(); run_ms(23400); press('l'); run_ms(41300); press('l'); run_ms(5200); shot("45_stopwatch");
    code(K_TAB); press(';'); press(';'); run_ms(100); shot("46_timer");
    for (int i = 0; i < 6; i++) press('.');
    enter(); run_ms(25000); shot("47_timer_running");
    run_ms(35000); run_ms(150); shot("48_timer_ringing");
    // an app with a bug: the message says where
    home();
    broken_app();
    open_app("App"); for (int i = 0; i < 5; i++) press('.');   // "Rotta" comes after "Dadi"
    enter(); shot("49_app_error");
    back(); code(K_DELETE); shot("50_app_remove_confirm");
    press('/'); enter(); shot("51_app_removed");
    // Dice
    open_app("Dadi"); shot("54_dice_start");
    enter(); run_ms(250); shot("55_dice_rolling");
    run_ms(600); shot("56_dice_d20");
    press('m'); enter(); run_ms(800); shot("57_dice_advantage");
    keys("3d8+2"); shot("58_dice_typing");
    enter(); run_ms(800); shot("59_dice_many");
    keys("8d6"); enter(); run_ms(800);
    press('s'); keys("Palla di fuoco"); shot("60_dice_name");
    enter(); press('l'); shot("61_dice_saved");
    back(); keys("dh+1"); enter(); run_ms(800); shot("62_dice_daggerheart");
    code(K_DELETE);   // back to d20
    for (int i = 0; i < 150; i++) { enter(); run_ms(700); }
    press('h'); shot("63_dice_history");
    back(); press('c'); shot("64_dice_abilities");
    back(); press('i'); shot("65_dice_stats");
    back(); press('?'); shot("66_dice_keys");
    back(); press('/'); press('.'); press('-'); shot("67_dice_changed");

    // English
    reset_state();
    g_set.lang = LANG_EN;
    open_app("Apps"); shot("52_apps_en");
    enter(); shot("53_store_en");
    back(); for (int i = 0; i < 3; i++) press('.');   // 2048, Calculator, Dice
    enter(); enter(); run_ms(800); shot("68_dice_en");
    return 0;
}
