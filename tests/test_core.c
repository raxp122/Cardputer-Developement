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

static void test_app_names(void)
{
    CHECK(app_id_ok("snake") && app_id_ok("my-app_2") && app_id_ok("a"));
    CHECK(!app_id_ok("") && !app_id_ok("Snake") && !app_id_ok("../x") && !app_id_ok("a b"));
    CHECK(!app_id_ok("abcdefghijklmnopqrstuvwxy"));   // 25 characters
    CHECK(app_file_ok("main.lua") && app_file_ok("best-score.txt") && app_file_ok("A_1"));
    CHECK(!app_file_ok("") && !app_file_ok(".hidden") && !app_file_ok("..") && !app_file_ok("a/b"));
    CHECK(!app_file_ok("../main.lua") && !app_file_ok("a\\b") && !app_file_ok("caffè.txt"));
    CHECK(!app_file_ok("01234567890123456789012345678901234567890"));   // 41 characters
}

static void test_key_names(void)
{
    char n[10];
    key_ev_t e = {.code = K_CHAR, .ch = 'a'};
    key_name(&e, n); CHECK(strcmp(n, "a") == 0);
    e.ch = '/'; key_name(&e, n); CHECK(strcmp(n, "/") == 0);
    e = (key_ev_t){.code = K_ENTER}; key_name(&e, n); CHECK(strcmp(n, "enter") == 0);
    e.code = K_BACKSPACE; key_name(&e, n); CHECK(strcmp(n, "backspace") == 0);
    e.code = K_UP; key_name(&e, n); CHECK(strcmp(n, "up") == 0);
    e.code = K_RIGHT; key_name(&e, n); CHECK(strcmp(n, "right") == 0);
    e.code = K_F1; key_name(&e, n); CHECK(strcmp(n, "f1") == 0);
    e.code = K_F12; key_name(&e, n); CHECK(strcmp(n, "f12") == 0);
    e.code = K_HOME; key_name(&e, n); CHECK(strcmp(n, "home") == 0);
    e.code = K_NONE; key_name(&e, n); CHECK(n[0] == 0);
    CHECK(strcmp(nav_name(NAV_OK), "ok") == 0 && strcmp(nav_name(NAV_BACK), "back") == 0);
    CHECK(nav_name(NAV_NONE) == NULL);
}

static void test_store_line(void)
{
    store_item_t it;
    CHECK(store_parse_line("snake\t1.2\t3456\tSnake\tSerpente\tThe classic\tIl classico\n", &it));
    CHECK(strcmp(it.id, "snake") == 0 && strcmp(it.version, "1.2") == 0 && it.size == 3456);
    CHECK(strcmp(it.name, "Snake") == 0 && strcmp(it.name_it, "Serpente") == 0);
    CHECK(strcmp(it.desc, "The classic") == 0 && strcmp(it.desc_it, "Il classico") == 0);
    // the Italian fields can be missing
    CHECK(store_parse_line("calc\t1\t10\tCalculator", &it) && !it.name_it[0] && !it.desc[0]);
    CHECK(store_parse_line("calc\t1\t10\tCalculator\t\tDoes sums\r\n", &it) && strcmp(it.desc, "Does sums") == 0);
    CHECK(!store_parse_line("# comment", &it));
    CHECK(!store_parse_line("", &it));
    CHECK(!store_parse_line("Bad Id\t1\t10\tX", &it));
    CHECK(!store_parse_line("x\t1\tabc\tX", &it));
    CHECK(!store_parse_line("x\t1\t0\tX", &it));
    CHECK(!store_parse_line("x\t1\t999999999\tX", &it));
    CHECK(!store_parse_line("x\t1\t10", &it));
    CHECK(!store_parse_line("x\t\t10\tX", &it));
    // long names are cut on a whole character
    CHECK(store_parse_line("x\t1\t10\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaè", &it));
    CHECK(strlen(it.name) == 30 && it.name[29] == 'a');
}

typedef struct { const uint8_t *p; int n, pos; char names[4][16]; int sizes[4]; int files; char last[64]; } mem_t;
static int m_read(void *c, void *b, int n)
{
    mem_t *m = c;
    int r = m->n - m->pos < n ? m->n - m->pos : n;
    memcpy(b, m->p + m->pos, r);
    m->pos += r;
    return r;
}
static bool m_begin(void *c, const char *name, uint32_t size)
{
    mem_t *m = c;
    if (m->files < 4) { snprintf(m->names[m->files], 16, "%s", name); m->sizes[m->files] = (int)size; }
    m->last[0] = 0;
    return true;
}
static bool m_data(void *c, const void *b, int n)
{
    mem_t *m = c;
    strncat(m->last, b, (size_t)n);
    return true;
}
static bool m_end(void *c) { ((mem_t *)c)->files++; return true; }

static int unpack(const char *bytes, int n, mem_t *m)
{
    memset(m, 0, sizeof(*m));
    m->p = (const uint8_t *)bytes;
    m->n = n;
    tpk_io_t io = {m_read, m_begin, m_data, m_end, m};
    return tpk_unpack(&io);
}

static void test_tpk(void)
{
    mem_t m;
    static const char ok[] = "TPK1\x08main.lua\x05\0\0\0hello\x08" "app.json\x02\0\0\0{}\0";
    CHECK(unpack(ok, sizeof(ok) - 1, &m) == 2);
    CHECK(m.files == 2 && strcmp(m.names[0], "main.lua") == 0 && m.sizes[0] == 5);
    CHECK(strcmp(m.names[1], "app.json") == 0 && strcmp(m.last, "{}") == 0);
    // only a check: no callbacks for the files
    tpk_io_t io = {m_read, NULL, NULL, NULL, &m};
    m.pos = 0;
    CHECK(tpk_unpack(&io) == 2);
    static const char empty[] = "TPK1\0";
    CHECK(unpack(empty, sizeof(empty) - 1, &m) == 0);
    static const char magic[] = "ZIP1\0";
    CHECK(unpack(magic, sizeof(magic) - 1, &m) == TPK_ERR_FORMAT);
    static const char path[] = "TPK1\x06../a.b\x01\0\0\0x\0";
    CHECK(unpack(path, sizeof(path) - 1, &m) == TPK_ERR_NAME);
    static const char trunc[] = "TPK1\x08main.lua\x05\0\0\0hel";
    CHECK(unpack(trunc, sizeof(trunc) - 1, &m) == TPK_ERR_FORMAT);
    static const char noend[] = "TPK1\x08main.lua\x01\0\0\0h";
    CHECK(unpack(noend, sizeof(noend) - 1, &m) == TPK_ERR_FORMAT);
    static const char big[] = "TPK1\x08main.lua\0\0\x10\0";
    CHECK(unpack(big, sizeof(big) - 1, &m) == TPK_ERR_SIZE);
    static const char nul[] = "TPK1\x03" "a\0b\x01\0\0\0x\0";
    CHECK(unpack(nul, sizeof(nul) - 1, &m) == TPK_ERR_NAME);
}

static void test_json_bool(void)
{
    CHECK(json_get_bool("{\"wifi\": true}", "wifi", false));
    CHECK(!json_get_bool("{\"wifi\":false}", "wifi", true));
    CHECK(json_get_bool("{\"name\": \"x\"}", "wifi", true));
    CHECK(!json_get_bool("{\"wifi\": \"yes\"}", "wifi", false));
    CHECK(json_get_bool("{\n  \"wifi\" :\n true\n}", "wifi", false));
    CHECK(!json_get_bool(NULL, "wifi", false));
}

static void test_names(void)
{
    CHECK(text_fold('A') == 'a' && text_fold('z') == 'z' && text_fold('1') == '1');
    CHECK(text_fold(0xC9) == 'e' && text_fold(0xE0) == 'a' && text_fold(0xF9) == 'u');
    CHECK(text_fold(0xD7) == 0xD7 && text_fold(0xF7) == 0xF7 && text_fold(0x20AC) == 0x20AC);
    CHECK(name_cmp("abc", "ABC") == 0 && name_cmp("a", "b") < 0 && name_cmp("b", "a") > 0);
    CHECK(name_cmp("Ab", "abc") < 0 && name_cmp("abc", "Ab") > 0);
    CHECK(name_cmp("\xc3\x89tude", "etude") == 0);           // Étude
    CHECK(name_cmp("\xc3\x88", "f") < 0);                     // È before f
    CHECK(name_cmp("2048", "App") < 0 && name_cmp("Wi-Fi", "Snake") > 0);
    CHECK(search_score("Snake", "") == 1 && search_score("Snake", "  ") == 1);
    CHECK(search_score("Snake", "sn") == 3 && search_score("Snake", "SNAKE") == 3);
    CHECK(search_score("Snake", "ake") == 1 && search_score("Snake", "x") == 0);
    CHECK(search_score("Test tastiera", "tas") == 2);
    CHECK(search_score("Test tastiera", "te") == 3);
    CHECK(search_score("Porta Grove", " grove ") == 2);
    CHECK(search_score("Wi-Fi", "fi") == 2 && search_score("Wi-Fi", "wi-f") == 3);
    CHECK(search_score("Caff\xc3\xa8", "caffe") == 3);      // Caffè
    CHECK(search_score("Info", "infos") == 0 && search_score("", "a") == 0);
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
    test_app_names();
    test_key_names();
    test_store_line();
    test_tpk();
    test_names();
    test_json_bool();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
