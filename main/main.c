// main.c - TesseraOS for the M5Stack Cardputer: start-up and the UI loop.
// One task draws and reads the keyboard (every 10 ms); Wi-Fi and updates run in their own tasks.
#include <stdio.h>
#include "apps.h"
#include "board.h"
#include "display.h"
#include "gfx.h"
#include "i18n.h"
#include "kbd.h"
#include "lapp.h"
#include "ota.h"
#include "sd.h"
#include "settings.h"
#include "ui.h"
#include "wifi_mgr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "main";
static bool screen_off;

static void screen_wake(void)
{
    screen_off = false;
    display_sleep(false);
    ui_dirty();
    ui_draw();
    display_flush();
    board_backlight(g_set.brightness);
}

void app_main(void)
{
    settings_load();
    board_init();
    gfx_init(display_init());
    kbd_init();
    ui_init(&home_screen);
    ui_draw();
    display_flush();
    board_backlight(g_set.brightness);
    ESP_LOGI(TAG, "TesseraOS %s from %s", ota_current(), ota_running_slot());

    sd_mount();
    wifi_mgr_init();
    bool first_run = ota_pending_verify();
    if (first_run) {
        char t[64];
        snprintf(t, sizeof(t), T(S_UPDATED), ota_current());
        ui_toast(t);
    }
    ota_auto_start();

    uint32_t last_tick = 0, last_input = board_ms();
    bool confirmed = false;
    key_ev_t ev[8];
    for (;;) {
        uint32_t now = board_ms();
        int n = kbd_poll(now, ev, 8);
        for (int i = 0; i < n; i++) {
            last_input = now;
            if (screen_off) {   // the key that wakes the screen does nothing else
                screen_wake();
                break;
            }
            ui_key(&ev[i]);
        }
        // an app that needs to be seen (a timer that rings)
        if (lapp_awake()) {
            last_input = now;
            if (screen_off) screen_wake();
        }
        if (now - last_tick >= 100) {
            last_tick = now;
            board_poll();
            ui_tick();
        }
        ui_frame(now);
        // a new firmware that ran this long without crashing is kept
        if (!confirmed && now > 15000) {
            confirmed = true;
            ota_mark_valid();
        }
        bool busy = ota_state() == OTA_DOWNLOADING || ota_state() == OTA_DONE;
        if (!screen_off && g_set.sleep_s && !busy && now - last_input > g_set.sleep_s * 1000u) {
            screen_off = true;
            board_backlight(0);
            display_sleep(true);
        }
        if (!screen_off && ui_needs_draw()) {
            ui_draw();
            display_flush();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
