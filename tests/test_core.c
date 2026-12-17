// Native tests of the pure logic (main/core.c): make -C tests
#include "core.h"
#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int kid(int row, int col) { return row * KBD_COLS + col; }

static void test_matrix(void)
{
    // every (line, input) pair is a different key and all 56 keys are covered
    int seen[KBD_KEYS] = {0};
    for (int l = 0; l < KBD_LINES; l++)
        for (int i = 0; i < KBD_INPUTS; i++) {
            int k = kbd_key_id(l, i);
            CHECK(k >= 0 && k < KBD_KEYS);
            if (k >= 0 && k < KBD_KEYS) seen[k]++;
        }
    for (int k = 0; k < KBD_KEYS; k++) CHECK(seen[k] == 1);
    // from the M5Cardputer library: line 3, input 0 -> x 1, y 0 = "1"
    CHECK(kbd_key_id(3, 0) == kid(0, 1));
    // line 7, input 0 -> x 0, y 0 = "esc / `"
    CHECK(kbd_key_id(7, 0) == kid(0, 0));
    // line 4, input 6 -> x 12, y 3 = "/"
    CHECK(kbd_key_id(4, 6) == kid(3, 12));
    // line 0, input 6 -> x 13, y 3 = space
    CHECK(kbd_key_id(0, 6) == kid(3, 13));
    CHECK(kbd_key_id(8, 0) == -1 && kbd_key_id(0, 7) == -1);
    CHECK(!strcmp(key_label(KID_FN), "fn") && !strcmp(key_label(KID_SHIFT), "Aa"));
    CHECK(!strcmp(key_label(KID_CTRL), "ctrl") && !strcmp(key_label(KID_ALT), "alt"));
}

static void test_translate(void)
{
    key_ev_t e;
    CHECK(key_translate(kid(1, 1), 0, &e) && e.code == K_CHAR && e.ch == 'q');
    CHECK(key_translate(kid(1, 1), MOD_SHIFT, &e) && e.ch == 'Q');
    CHECK(key_translate(kid(0, 1), MOD_SHIFT, &e) && e.ch == '!');
    CHECK(key_translate(kid(0, 13), 0, &e) && e.code == K_BACKSPACE);
    CHECK(key_translate(kid(0, 13), MOD_FN, &e) && e.code == K_DELETE);
    CHECK(key_translate(kid(0, 0), 0, &e) && e.code == K_CHAR && e.ch == '`');
    CHECK(key_translate(kid(0, 0), MOD_FN, &e) && e.code == K_ESC);
    CHECK(key_translate(kid(0, 1), MOD_FN, &e) && e.code == K_F1);
    CHECK(key_translate(kid(0, 12), MOD_FN, &e) && e.code == K_F12);
    CHECK(key_translate(kid(2, 11), MOD_FN, &e) && e.code == K_UP);
    CHECK(key_translate(kid(3, 11), MOD_FN, &e) && e.code == K_DOWN);
    CHECK(key_translate(kid(3, 10), MOD_FN, &e) && e.code == K_LEFT);
    CHECK(key_translate(kid(3, 12), MOD_FN, &e) && e.code == K_RIGHT);
    CHECK(key_translate(kid(2, 13), 0, &e) && e.code == K_ENTER);
    CHECK(key_translate(kid(1, 0), 0, &e) && e.code == K_TAB);
    CHECK(key_translate(kid(3, 13), 0, &e) && e.code == K_CHAR && e.ch == ' ');
    // fn on a key without a fn meaning: the normal key
    CHECK(key_translate(kid(1, 1), MOD_FN, &e) && e.code == K_CHAR && e.ch == 'q');
    // modifiers alone are not events
    CHECK(!key_translate(KID_FN, 0, &e));
    CHECK(!key_translate(KID_SHIFT, 0, &e));
    CHECK(!key_translate(KID_CTRL, 0, &e));
    CHECK(!key_translate(KID_OPT, 0, &e));
    CHECK(!key_translate(KID_ALT, 0, &e));
    CHECK(!key_translate(99, 0, &e));
}

static void test_nav(void)
{
    key_ev_t e;
    key_translate(kid(2, 11), 0, &e); CHECK(key_nav(&e) == NAV_UP);       // ;
    key_translate(kid(3, 11), 0, &e); CHECK(key_nav(&e) == NAV_DOWN);     // .
    key_translate(kid(3, 10), 0, &e); CHECK(key_nav(&e) == NAV_LEFT);     // ,
    key_translate(kid(3, 12), 0, &e); CHECK(key_nav(&e) == NAV_RIGHT);    // /
    key_translate(kid(2, 11), MOD_FN, &e); CHECK(key_nav(&e) == NAV_UP);
    key_translate(kid(2, 13), 0, &e); CHECK(key_nav(&e) == NAV_OK);
    key_translate(kid(0, 13), 0, &e); CHECK(key_nav(&e) == NAV_BACK);
    key_translate(kid(0, 0), 0, &e); CHECK(key_nav(&e) == NAV_BACK);
    key_translate(kid(1, 1), 0, &e); CHECK(key_nav(&e) == NAV_NONE);
    key_translate(kid(2, 11), MOD_SHIFT, &e); CHECK(key_nav(&e) == NAV_NONE);   // ':'
}

static void test_update(void)
{
    kbd_state_t s;
    key_ev_t ev[8];
    kbd_state_init(&s);
    uint64_t q = 1ULL << kid(1, 1);
    // one scan only: not yet stable
    CHECK(kbd_update(&s, q, 0, ev, 8) == 0);
    CHECK(kbd_update(&s, q, 10, ev, 8) == 1 && ev[0].ch == 'q' && !ev[0].repeat);
    // held: nothing until the repeat delay
    CHECK(kbd_update(&s, q, 20, ev, 8) == 0);
    CHECK(kbd_update(&s, q, 10 + KBD_REPEAT_DELAY_MS, ev, 8) == 1 && ev[0].repeat);
    CHECK(kbd_update(&s, q, 20 + KBD_REPEAT_DELAY_MS, ev, 8) == 0);
    CHECK(kbd_update(&s, q, 10 + KBD_REPEAT_DELAY_MS + KBD_REPEAT_MS, ev, 8) == 1);
    // a bounce (one scan open) does not release it
    kbd_update(&s, 0, 2000, ev, 8);
    CHECK(s.stable & q);
    kbd_update(&s, q, 2010, ev, 8);
    CHECK(s.stable & q);
    // released
    kbd_update(&s, 0, 3000, ev, 8);
    kbd_update(&s, 0, 3010, ev, 8);
    CHECK(s.stable == 0 && s.rep_kid == -1);
    // shift held, then a
    uint64_t sh = 1ULL << KID_SHIFT, a = 1ULL << kid(2, 2);
    kbd_update(&s, sh, 4000, ev, 8);
    CHECK(kbd_update(&s, sh, 4010, ev, 8) == 0);
    kbd_update(&s, sh | a, 4020, ev, 8);
    CHECK(kbd_update(&s, sh | a, 4030, ev, 8) == 1 && ev[0].ch == 'A' && (ev[0].mods & MOD_SHIFT));
    // two keys in the same scan
    kbd_state_init(&s);
    uint64_t two = (1ULL << kid(1, 2)) | (1ULL << kid(1, 3));
    kbd_update(&s, two, 0, ev, 8);
    CHECK(kbd_update(&s, two, 10, ev, 8) == 2);
    CHECK(kbd_mods((1ULL << KID_FN) | (1ULL << KID_CTRL)) == (MOD_FN | MOD_CTRL));
}

static void test_versions(void)
{
    CHECK(version_compare("0.1.12", "0.1.9") > 0);
    CHECK(version_compare("0.1.9", "0.1.12") < 0);
    CHECK(version_compare("0.1.0-dev", "0.1.0") == 0);
    CHECK(version_compare("v0.2.0", "0.1.99") > 0);
    CHECK(version_compare("1.0", "0.9.9") > 0);
    CHECK(version_compare("", "0.0.1") < 0);
    char v[16];
    CHECK(json_get_str("{\"version\":\"0.1.7\"}", "version", v, sizeof(v)) && !strcmp(v, "0.1.7"));
    CHECK(json_get_str("{ \"version\" : \"0.1.8\" }\n", "version", v, sizeof(v)) && !strcmp(v, "0.1.8"));
    CHECK(!json_get_str("{\"name\":\"x\"}", "version", v, sizeof(v)));
    CHECK(!json_get_str("{\"version\":\"0123456789abcdefgh\"}", "version", v, sizeof(v)));
    CHECK(!json_get_str("{\"version\":12}", "version", v, sizeof(v)));
}

static void test_misc(void)
{
    CHECK(battery_pct(4250) == 100);
    CHECK(battery_pct(3200) == 0);
    CHECK(battery_pct(3800) == 52);
    CHECK(battery_pct(3775) > 40 && battery_pct(3775) < 52);
    for (int mv = 3200; mv < 4300; mv += 7) CHECK(battery_pct(mv) <= battery_pct(mv + 7));
    CHECK(rssi_bars(-50) == 4 && rssi_bars(-70) == 2 && rssi_bars(-90) == 0 && rssi_bars(0) == 0);

    const char *s = "aè€";
    CHECK(utf8_next(&s) == 'a');
    CHECK(utf8_next(&s) == 0xE8);
    CHECK(utf8_next(&s) == 0x20AC);
    CHECK(*s == 0);
    const char *bad = "\xff" "b";
    CHECK(utf8_next(&bad) == '?' && *bad == 'b');
    char t[16] = "caffè";
    utf8_pop(t); CHECK(!strcmp(t, "caff"));
    utf8_pop(t); CHECK(!strcmp(t, "caf"));
    t[0] = 0; utf8_pop(t); CHECK(t[0] == 0);
    char z[16];
    fmt_size(z, sizeof(z), 512); CHECK(!strcmp(z, "512 B"));
    fmt_size(z, sizeof(z), 2048); CHECK(!strcmp(z, "2 KB"));
    fmt_size(z, sizeof(z), 3 * 1024 * 1024 / 2); CHECK(!strcmp(z, "1.5 MB"));
}

static void test_grove(void)
{
    CHECK(grove_unit_name(0x44) && strstr(grove_unit_name(0x44), "ENV IV"));
    CHECK(grove_unit_chip(0x62) && strstr(grove_unit_chip(0x62), "SCD40"));
    CHECK(grove_unit_name(0x29) && strstr(grove_unit_name(0x29), "ToF"));
    CHECK(grove_unit_name(0x00) == NULL && grove_unit_chip(0x7F) == NULL);
    // every known address is a valid 7-bit address outside the reserved ranges
    for (int a = 0; a < 0x80; a++)
        if (grove_unit_name((uint8_t)a)) CHECK(a >= 0x08 && a <= 0x77 && grove_unit_chip((uint8_t)a));
}

int main(void)
{
    test_matrix();
    test_translate();
    test_nav();
    test_update();
    test_versions();
    test_misc();
    test_grove();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
