// settings.h - persistent settings (NVS namespace "tessera", one blob).
// New fields go at the END of the struct: an older blob is read over the defaults, so the
// fields it does not have keep their default values. Move SETTINGS_LEN to the last field, and
// prefer new fields whose default is 0.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t  brightness;        // 5-100
    uint8_t  lang;              // lang_t (i18n.h)
    uint16_t sleep_s;           // screen off after this idle time (0 = never)
    uint8_t  wifi_on;
    char     wifi_ssid[33];
    char     wifi_pass[65];
    uint8_t  ota_auto;          // check for a new release when internet is available
    uint8_t  tz;                // index in TZONES (settings.c)
} settings_t;

extern settings_t g_set;

#define SETTINGS_LEN (offsetof(settings_t, tz) + sizeof(uint8_t))

void settings_load(void);
void settings_save(void);
void settings_reset(void);   // the Wi-Fi network is kept

// time zones offered in Settings (POSIX TZ strings)
typedef struct { const char *name, *tz; } tzone_t;
extern const tzone_t TZONES[];
extern const int TZONES_N;
void settings_apply_tz(void);
