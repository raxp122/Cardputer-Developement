// core.c - see core.h
#include "core.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------- keyboard ---------------- */

int kbd_key_id(int line, int input)
{
    if (line < 0 || line >= KBD_LINES || input < 0 || input >= KBD_INPUTS) return -1;
    // lines 4-7 are the even columns, lines 0-3 the odd ones; line 0/4 is the bottom row
    int x = line > 3 ? input * 2 : input * 2 + 1;
    int y = 3 - (line & 3);
    return y * KBD_COLS + x;
}

// special values in the keymap (outside printable ASCII)
enum { S_NONE = 0, S_BS = 1, S_TAB, S_ENTER, S_FN, S_SHIFT, S_CTRL, S_OPT, S_ALT };

typedef struct { char first, second; uint8_t fn; } keydef_t;

static const keydef_t KEYMAP[KBD_KEYS] = {
    // row 0
    {'`', '~', K_ESC}, {'1', '!', K_F1}, {'2', '@', K_F1 + 1}, {'3', '#', K_F1 + 2},
    {'4', '$', K_F1 + 3}, {'5', '%', K_F1 + 4}, {'6', '^', K_F1 + 5}, {'7', '&', K_F1 + 6},
    {'8', '*', K_F1 + 7}, {'9', '(', K_F1 + 8}, {'0', ')', K_F1 + 9}, {'-', '_', K_F1 + 10},
    {'=', '+', K_F1 + 11}, {S_BS, S_BS, K_DELETE},
    // row 1
    {S_TAB, S_TAB, 0}, {'q', 'Q', 0}, {'w', 'W', 0}, {'e', 'E', 0}, {'r', 'R', 0}, {'t', 'T', 0},
    {'y', 'Y', 0}, {'u', 'U', 0}, {'i', 'I', 0}, {'o', 'O', 0}, {'p', 'P', 0}, {'[', '{', 0},
    {']', '}', 0}, {'\\', '|', 0},
    // row 2
    {S_FN, S_FN, 0}, {S_SHIFT, S_SHIFT, 0}, {'a', 'A', 0}, {'s', 'S', 0}, {'d', 'D', 0},
    {'f', 'F', 0}, {'g', 'G', 0}, {'h', 'H', 0}, {'j', 'J', 0}, {'k', 'K', 0}, {'l', 'L', 0},
    {';', ':', K_UP}, {'\'', '"', 0}, {S_ENTER, S_ENTER, 0},
    // row 3
    {S_CTRL, S_CTRL, 0}, {S_OPT, S_OPT, 0}, {S_ALT, S_ALT, 0}, {'z', 'Z', 0}, {'x', 'X', 0},
    {'c', 'C', 0}, {'v', 'V', 0}, {'b', 'B', 0}, {'n', 'N', 0}, {'m', 'M', 0},
    {',', '<', K_LEFT}, {'.', '>', K_DOWN}, {'/', '?', K_RIGHT}, {' ', ' ', 0},
};

static const char *const LABELS[KBD_KEYS] = {
    "esc", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "del",
    "tab", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "[", "]", "\\",
    "fn", "Aa", "a", "s", "d", "f", "g", "h", "j", "k", "l", ";", "'", "ok",
    "ctrl", "opt", "alt", "z", "x", "c", "v", "b", "n", "m", ",", ".", "/", "spc",
};

const char *key_label(int kid)
{
    return kid >= 0 && kid < KBD_KEYS ? LABELS[kid] : "?";
}

bool key_translate(int kid, uint8_t mods, key_ev_t *out)
{
    if (kid < 0 || kid >= KBD_KEYS) return false;
    const keydef_t *k = &KEYMAP[kid];
    if (k->first >= S_FN && k->first <= S_ALT) return false;
    key_ev_t e = {.code = K_NONE, .ch = 0, .mods = mods, .kid = (uint8_t)kid, .repeat = false};
    if ((mods & MOD_FN) && k->fn) {
        e.code = k->fn;
    } else if (k->first == S_BS) {
        e.code = K_BACKSPACE;
    } else if (k->first == S_TAB) {
        e.code = K_TAB;
    } else if (k->first == S_ENTER) {
        e.code = K_ENTER;
    } else {
        e.code = K_CHAR;
        e.ch = (mods & MOD_SHIFT) ? k->second : k->first;
    }
    *out = e;
    return true;
}

nav_t key_nav(const key_ev_t *e)
{
    switch (e->code) {
    case K_UP: return NAV_UP;
    case K_DOWN: return NAV_DOWN;
    case K_LEFT: return NAV_LEFT;
    case K_RIGHT: return NAV_RIGHT;
    case K_ENTER: return NAV_OK;
    case K_BACKSPACE: case K_ESC: return NAV_BACK;
    case K_HOME: return NAV_HOME;
    case K_CHAR:
        switch (e->ch) {
        case ';': return NAV_UP;
        case '.': return NAV_DOWN;
        case ',': return NAV_LEFT;
        case '/': return NAV_RIGHT;
        case '`': return NAV_BACK;
        case ' ': return NAV_OK;
        }
        return NAV_NONE;
    }
    return NAV_NONE;
}

uint8_t kbd_mods(uint64_t st)
{
    uint8_t m = 0;
    if (st & (1ULL << KID_SHIFT)) m |= MOD_SHIFT;
    if (st & (1ULL << KID_FN)) m |= MOD_FN;
    if (st & (1ULL << KID_CTRL)) m |= MOD_CTRL;
    if (st & (1ULL << KID_OPT)) m |= MOD_OPT;
    if (st & (1ULL << KID_ALT)) m |= MOD_ALT;
    return m;
}

void kbd_state_init(kbd_state_t *s)
{
    memset(s, 0, sizeof(*s));
    s->rep_kid = -1;
}

int kbd_update(kbd_state_t *s, uint64_t raw, uint32_t now, key_ev_t *out, int max)
{
    int n = 0;
    // debounce: a bit changes only when two scans in a row agree
    uint64_t agree = ~(raw ^ s->prev_raw);
    s->prev_raw = raw;
    uint64_t old = s->stable;
    s->stable = (s->stable & ~agree) | (raw & agree);
    uint64_t pressed = s->stable & ~old;
    uint8_t mods = kbd_mods(s->stable);

    if (s->rep_kid >= 0 && !(s->stable & (1ULL << s->rep_kid))) s->rep_kid = -1;

    for (int k = 0; k < KBD_KEYS && n < max; k++) {
        if (!(pressed & (1ULL << k))) continue;
        key_ev_t e;
        if (!key_translate(k, mods, &e)) continue;
        out[n++] = e;
        s->rep_kid = k;
        s->rep_next = now + KBD_REPEAT_DELAY_MS;
    }
    if (n == 0 && s->rep_kid >= 0 && (int32_t)(now - s->rep_next) >= 0 && n < max) {
        key_ev_t e;
        if (key_translate(s->rep_kid, mods, &e)) {
            e.repeat = true;
            out[n++] = e;
        }
        s->rep_next = now + KBD_REPEAT_MS;
    }
    return n;
}

/* ---------------- versions ---------------- */

static void parse_ver(const char *s, int v[3])
{
    v[0] = v[1] = v[2] = 0;
    if (!s) return;
    if (*s == 'v' || *s == 'V') s++;
    for (int i = 0; i < 3 && *s; i++) {
        if (!isdigit((unsigned char)*s)) break;
        v[i] = (int)strtol(s, (char **)&s, 10);
        if (*s != '.') break;
        s++;
    }
}

int version_compare(const char *a, const char *b)
{
    int x[3], y[3];
    parse_ver(a, x);
    parse_ver(b, y);
    for (int i = 0; i < 3; i++)
        if (x[i] != y[i]) return x[i] > y[i] ? 1 : -1;
    return 0;
}

bool json_get_str(const char *json, const char *key, char *out, size_t n)
{
    if (!json || !key || !n) return false;
    char pat[48];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *k = strstr(json, pat);
    if (!k) return false;
    const char *p = k + strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != ':') return false;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return false;
    const char *e = strchr(p + 1, '"');
    if (!e) return false;
    size_t len = (size_t)(e - p - 1);
    if (len == 0 || len >= n) return false;
    memcpy(out, p + 1, len);
    out[len] = 0;
    return true;
}

bool json_get_bool(const char *json, const char *key, bool def)
{
    if (!json || !key) return def;
    char pat[48];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *k = strstr(json, pat);
    if (!k) return def;
    const char *p = k + strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != ':') return def;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (!strncmp(p, "true", 4)) return true;
    if (!strncmp(p, "false", 5)) return false;
    return def;
}

/* ---------------- battery ---------------- */

int battery_pct(int mv)
{
    static const struct { int mv, pct; } curve[] = {
        {4180, 100}, {4100, 92}, {4000, 82}, {3920, 72}, {3850, 62}, {3800, 52},
        {3750, 40}, {3700, 28}, {3650, 18}, {3600, 11}, {3500, 5}, {3300, 0},
    };
    const int N = sizeof(curve) / sizeof(curve[0]);
    if (mv >= curve[0].mv) return 100;
    if (mv <= curve[N - 1].mv) return 0;
    for (int i = 1; i < N; i++) {
        if (mv >= curve[i].mv) {
            int dv = curve[i - 1].mv - curve[i].mv, dp = curve[i - 1].pct - curve[i].pct;
            return curve[i].pct + (mv - curve[i].mv) * dp / dv;
        }
    }
    return 0;
}

/* ---------------- Wi-Fi ---------------- */

int rssi_bars(int rssi)
{
    if (rssi == 0) return 0;
    if (rssi >= -55) return 4;
    if (rssi >= -65) return 3;
    if (rssi >= -75) return 2;
    if (rssi >= -85) return 1;
    return 0;
}

/* ---------------- Grove port A (I2C) ---------------- */

static const struct { uint8_t addr; const char *unit, *chip; } GROVE[] = {
    {0x23, "DLight", "BH1750"},
    {0x28, "RFID 2", "WS1850S"},
    {0x29, "ToF / ToF4M / Color", "VL53L0X / VL53L1X / TCS34725"},
    {0x32, "Thermal2", "MLX90640 + MCU"},
    {0x33, "Thermal", "MLX90640"},
    {0x3C, "OLED", "SH1107 / SSD1306"},
    {0x44, "ENV III / ENV IV", "SHT30 / SHT40"},
    {0x48, "ADC", "ADS1115 / ADS1100"},
    {0x51, "RTC", "BM8563"},
    {0x57, "Mini Heart / Ultrasonic I2C", "MAX30100 / RCWL-9620"},
    {0x58, "TVOC/eCO2", "SGP30"},
    {0x5A, "NCIR", "MLX90614"},
    {0x5F, "CardKB", "CardKB"},
    {0x62, "CO2 / CO2L", "SCD40 / SCD41"},
    {0x68, "IMU", "MPU6886 / BMI270"},
    {0x69, "IMU", "BMI270"},
    {0x70, "ENV III / PaHub", "QMP6988 / PCA9548"},
    {0x73, "Gesture", "PAJ7620U2"},
    {0x76, "ENV IV / ENV Pro", "BMP280 / BME688"},
    {0x77, "Barometer", "BMP280 / BME280 / BME688"},
};

static int grove_find(uint8_t addr)
{
    for (size_t i = 0; i < sizeof(GROVE) / sizeof(GROVE[0]); i++)
        if (GROVE[i].addr == addr) return (int)i;
    return -1;
}

const char *grove_unit_name(uint8_t addr) { int i = grove_find(addr); return i < 0 ? NULL : GROVE[i].unit; }
const char *grove_unit_chip(uint8_t addr) { int i = grove_find(addr); return i < 0 ? NULL : GROVE[i].chip; }

/* ---------------- text ---------------- */

uint32_t text_fold(uint32_t c)
{
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c < 0xC0 || c > 0xFF) return c;
    // 0xC0-0xFF of Latin-1 to the plain letter
    static const char base[] = "aaaaaaaceeeeiiiidnooooo*ouuuuyts"   // C0-DF
                               "aaaaaaaceeeeiiiidnooooo/ouuuuyty";  // E0-FF
    char b = base[c - 0xC0];
    return (b == '*' || b == '/') ? c : (uint32_t)b;
}

int name_cmp(const char *a, const char *b)
{
    while (*a && *b) {
        uint32_t x = text_fold(utf8_next(&a)), y = text_fold(utf8_next(&b));
        if (x != y) return x < y ? -1 : 1;
    }
    return *a ? 1 : *b ? -1 : 0;
}

// does the folded name at s start with the folded query q (of n code points)?
static bool fold_prefix(const char *s, const uint32_t *q, int n)
{
    for (int i = 0; i < n; i++) {
        if (!*s || text_fold(utf8_next(&s)) != q[i]) return false;
    }
    return true;
}

int search_score(const char *name, const char *query)
{
    uint32_t q[48];
    int n = 0;
    while (*query == ' ') query++;
    while (*query && n < 48) q[n++] = text_fold(utf8_next(&query));
    while (n > 0 && q[n - 1] == ' ') n--;
    if (!n) return 1;
    int best = 0;
    bool word_start = true;
    for (const char *s = name; *s;) {
        if (fold_prefix(s, q, n)) {
            int sc = s == name ? 3 : word_start ? 2 : 1;
            if (sc > best) best = sc;
        }
        uint32_t c = utf8_next(&s);
        word_start = !((c >= '0' && c <= '9') || text_fold(c) != c || (c >= 'a' && c <= 'z') ||
                       (c >= 0xC0 && c <= 0xFF));
    }
    return best;
}

uint32_t utf8_next(const char **ps)
{
    const unsigned char *s = (const unsigned char *)*ps;
    uint32_t c = s[0];
    int len = 1;
    if (c < 0x80) {
        len = 1;
    } else if ((c & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        c = ((c & 0x1F) << 6) | (s[1] & 0x3F);
        len = 2;
    } else if ((c & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        c = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        len = 3;
    } else if ((c & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 &&
               (s[3] & 0xC0) == 0x80) {
        c = ((c & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
        len = 4;
    } else {
        c = '?';
    }
    *ps += len;
    return c;
}

void utf8_pop(char *s)
{
    size_t n = strlen(s);
    if (!n) return;
    n--;
    while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
    s[n] = 0;
}

void fmt_size(char *out, size_t n, uint64_t b)
{
    if (b >= 1024ULL * 1024 * 1024)
        snprintf(out, n, "%.1f GB", (double)b / (1024.0 * 1024 * 1024));
    else if (b >= 1024 * 1024)
        snprintf(out, n, "%.1f MB", (double)b / (1024.0 * 1024));
    else if (b >= 1024)
        snprintf(out, n, "%u KB", (unsigned)(b / 1024));
    else
        snprintf(out, n, "%u B", (unsigned)b);
}

/* ---------------- apps on the microSD ---------------- */

bool app_id_ok(const char *id)
{
    size_t n = strlen(id);
    if (n < 1 || n > 24) return false;
    for (size_t i = 0; i < n; i++) {
        char c = id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}

bool app_file_ok(const char *name)
{
    size_t n = strlen(name);
    if (n < 1 || n > 40 || name[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-'))
            return false;
    }
    return true;
}

void key_name(const key_ev_t *e, char *out)
{
    static const char *const NAMES[] = {
        [K_ENTER] = "enter", [K_BACKSPACE] = "backspace", [K_DELETE] = "delete", [K_TAB] = "tab",
        [K_ESC] = "esc", [K_UP] = "up", [K_DOWN] = "down", [K_LEFT] = "left", [K_RIGHT] = "right",
        [K_HOME] = "home",
    };
    out[0] = 0;
    if (e->code == K_CHAR) {
        out[0] = e->ch;
        out[1] = 0;
    } else if (e->code >= K_F1 && e->code <= K_F12) {
        snprintf(out, 10, "f%d", e->code - K_F1 + 1);
    } else if (e->code < sizeof(NAMES) / sizeof(NAMES[0]) && NAMES[e->code]) {
        strcpy(out, NAMES[e->code]);
    }
}

const char *nav_name(nav_t n)
{
    switch (n) {
    case NAV_UP: return "up";
    case NAV_DOWN: return "down";
    case NAV_LEFT: return "left";
    case NAV_RIGHT: return "right";
    case NAV_OK: return "ok";
    case NAV_BACK: return "back";
    case NAV_HOME: return "home";
    default: return NULL;
    }
}

// copies the field that starts at *p (up to a tab or the end of the line) and moves past it
static bool field(const char **p, char *out, size_t n)
{
    const char *s = *p;
    size_t len = strcspn(s, "\t\r\n");
    if (out) {
        size_t c = len < n - 1 ? len : n - 1;
        // never cut a UTF-8 sequence in half: stop before the first byte left out
        while (c < len && c > 0 && ((unsigned char)s[c] & 0xC0) == 0x80) c--;
        memcpy(out, s, c);
        out[c] = 0;
    }
    s += len;
    bool more = *s == '\t';
    if (more) s++;
    *p = s;
    return more;
}

bool store_parse_line(const char *line, store_item_t *it)
{
    memset(it, 0, sizeof(*it));
    if (!line[0] || line[0] == '#' || line[0] == '\n' || line[0] == '\r') return false;
    const char *p = line;
    char size[12];
    if (!field(&p, it->id, sizeof(it->id)) || !app_id_ok(it->id)) return false;
    if (!field(&p, it->version, sizeof(it->version)) || !it->version[0]) return false;
    if (!field(&p, size, sizeof(size))) return false;
    char *end;
    unsigned long v = strtoul(size, &end, 10);
    if (end == size || *end || v == 0 || v > TPK_MAX_TOTAL) return false;
    it->size = (uint32_t)v;
    bool more = field(&p, it->name, sizeof(it->name));
    if (!it->name[0]) return false;
    if (more) more = field(&p, it->name_it, sizeof(it->name_it));
    if (more) more = field(&p, it->desc, sizeof(it->desc));
    if (more) field(&p, it->desc_it, sizeof(it->desc_it));
    return true;
}

static bool read_all(const tpk_io_t *io, void *buf, int n)
{
    return io->read(io->ctx, buf, n) == n;
}

int tpk_unpack(const tpk_io_t *io)
{
    uint8_t hdr[4];
    if (!read_all(io, hdr, 4) || memcmp(hdr, "TPK1", 4) != 0) return TPK_ERR_FORMAT;
    uint32_t total = 0;
    int files = 0;
    for (;;) {
        uint8_t len;
        if (!read_all(io, &len, 1)) return TPK_ERR_FORMAT;
        if (len == 0) break;
        char name[64];
        if (len >= sizeof(name) || !read_all(io, name, len)) return TPK_ERR_FORMAT;
        name[len] = 0;
        if (strlen(name) != len || !app_file_ok(name)) return TPK_ERR_NAME;
        uint8_t sz[4];
        if (!read_all(io, sz, 4)) return TPK_ERR_FORMAT;
        uint32_t size = sz[0] | (sz[1] << 8) | (sz[2] << 16) | ((uint32_t)sz[3] << 24);
        if (size > TPK_MAX_TOTAL || total + size > TPK_MAX_TOTAL) return TPK_ERR_SIZE;
        total += size;
        if (io->begin && !io->begin(io->ctx, name, size)) return TPK_ERR_WRITE;
        uint8_t buf[256];
        while (size) {
            int n = size < sizeof(buf) ? (int)size : (int)sizeof(buf);
            if (!read_all(io, buf, n)) { if (io->end) io->end(io->ctx); return TPK_ERR_FORMAT; }
            if (io->data && !io->data(io->ctx, buf, n)) { if (io->end) io->end(io->ctx); return TPK_ERR_WRITE; }
            size -= (uint32_t)n;
        }
        if (io->end && !io->end(io->ctx)) return TPK_ERR_WRITE;
        files++;
    }
    return files;
}
