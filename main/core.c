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
