// settings.c - NVS storage. The NVS partition sits at the end of the flash (partitions.csv),
// where neither the USB image nor an OTA update ever writes.
#include "settings.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "settings";
settings_t g_set;

const tzone_t TZONES[] = {
    {"Europe/Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"UTC", "UTC0"},
    {"Europe/London", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Europe/Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"America/New_York", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0"},
    {"Asia/Tokyo", "JST-9"},
};
const int TZONES_N = sizeof(TZONES) / sizeof(TZONES[0]);

static void defaults(settings_t *s)
{
    memset(s, 0, sizeof(*s));
    s->brightness = 60;
    s->lang = 0;
    s->sleep_s = 60;
    s->wifi_on = 1;
    s->ota_auto = 1;
    s->tz = 0;
}

void settings_load(void)
{
    esp_err_t r = nvs_flash_init();
    if (r != ESP_OK) {
        // first start after another firmware: whatever was there is not an NVS of ours
        ESP_LOGW(TAG, "NVS init: %s, erasing it", esp_err_to_name(r));
        nvs_flash_erase();
        nvs_flash_init();
    }
    defaults(&g_set);
    nvs_handle_t h;
    if (nvs_open("tessera", NVS_READONLY, &h) == ESP_OK) {
        size_t len = 0;
        if (nvs_get_blob(h, "set", NULL, &len) == ESP_OK && len > 0) {
            uint8_t buf[sizeof(settings_t) + 64];
            if (len > sizeof(buf)) len = sizeof(buf);
            if (nvs_get_blob(h, "set", buf, &len) == ESP_OK)
                memcpy(&g_set, buf, len < sizeof(g_set) ? len : sizeof(g_set));
        }
        nvs_close(h);
    }
    if (g_set.brightness < 5 || g_set.brightness > 100) g_set.brightness = 60;
    if (g_set.lang > 1) g_set.lang = 0;
    if (g_set.tz >= TZONES_N) g_set.tz = 0;
    g_set.wifi_ssid[32] = 0;
    g_set.wifi_pass[64] = 0;
    settings_apply_tz();
}

void settings_save(void)
{
    nvs_handle_t h;
    if (nvs_open("tessera", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "set", &g_set, SETTINGS_LEN);
    nvs_commit(h);
    nvs_close(h);
}

void settings_reset(void)
{
    settings_t keep = g_set;
    defaults(&g_set);
    memcpy(g_set.wifi_ssid, keep.wifi_ssid, sizeof(keep.wifi_ssid));
    memcpy(g_set.wifi_pass, keep.wifi_pass, sizeof(keep.wifi_pass));
    g_set.wifi_on = keep.wifi_on;
    settings_save();
    settings_apply_tz();
}

void settings_apply_tz(void)
{
    setenv("TZ", TZONES[g_set.tz].tz, 1);
    tzset();
}
