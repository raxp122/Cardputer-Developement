// board.c - see board.h
#include "board.h"
#include "core.h"
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"

static const char *TAG = "board";

static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t cali;
static int bat_mv, bat_pct = -1;

uint32_t board_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void backlight_init(void)
{
    ledc_timer_config_t t = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 1000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&t);
    ledc_channel_config_t c = {
        .gpio_num = PIN_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ledc_channel_config(&c);
}

void board_backlight(int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    // below ~6 % of duty the backlight does not light: the scale starts there (as M5GFX does)
    uint32_t duty = pct ? 64 + (uint32_t)pct * (1023 - 64) / 100 : 0;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static int read_mv(void)
{
    int raw = 0, mv = 0;
    if (adc_oneshot_read(adc, ADC_CHANNEL_9, &raw) != ESP_OK) return 0;   // GPIO10 = ADC1 ch 9
    if (cali && adc_cali_raw_to_voltage(cali, raw, &mv) == ESP_OK) return mv * 2;
    return raw * 3300 * 2 / 4095;
}

void board_init(void)
{
    backlight_init();
    gpio_config_t g = {
        .pin_bit_mask = 1ULL << PIN_BTN_G0,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&g);

    adc_oneshot_unit_init_cfg_t u = {.unit_id = ADC_UNIT_1};
    if (adc_oneshot_new_unit(&u, &adc) == ESP_OK) {
        adc_oneshot_chan_cfg_t c = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
        adc_oneshot_config_channel(adc, ADC_CHANNEL_9, &c);
        adc_cali_curve_fitting_config_t cc = {
            .unit_id = ADC_UNIT_1, .chan = ADC_CHANNEL_9,
            .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_curve_fitting(&cc, &cali) != ESP_OK) cali = NULL;
        bat_mv = read_mv();
        bat_pct = bat_mv > 2500 ? battery_pct(bat_mv) : -1;
        ESP_LOGI(TAG, "battery %d mV", bat_mv);
    }
}

void board_poll(void)
{
    static uint32_t last;
    static int acc, n;
    if (!adc) return;
    uint32_t now = board_ms();
    if (now - last < 250) return;
    last = now;
    int mv = read_mv();
    if (mv <= 0) return;
    acc += mv;
    if (++n < 8) return;   // average of 8 readings (2 s)
    int avg = acc / n;
    acc = n = 0;
    // smooth, so the percentage does not jump around
    bat_mv = bat_mv ? (bat_mv * 3 + avg) / 4 : avg;
    bat_pct = bat_mv > 2500 ? battery_pct(bat_mv) : -1;
}

int board_battery_mv(void) { return bat_mv; }
int board_battery_pct(void) { return bat_pct; }
bool board_btn_g0(void) { return gpio_get_level(PIN_BTN_G0) == 0; }

static const char *reset_name(esp_reset_reason_t r)
{
    switch (r) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_USB: return "USB";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_EXT: return "reset pin";
    default: return "other";
    }
}

void board_sysinfo(sysinfo_t *si)
{
    memset(si, 0, sizeof(*si));
    const esp_app_desc_t *d = esp_app_get_description();
    snprintf(si->version, sizeof(si->version), "%s", d->version);
    snprintf(si->idf, sizeof(si->idf), "%s", esp_get_idf_version());
    snprintf(si->build, sizeof(si->build), "%s", d->date);
    const esp_partition_t *p = esp_ota_get_running_partition();
    snprintf(si->slot, sizeof(si->slot), "%s", p ? p->label : "?");
    uint8_t m[6];
    esp_read_mac(m, ESP_MAC_WIFI_STA);
    snprintf(si->mac, sizeof(si->mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    si->heap_free = esp_get_free_heap_size();
    si->heap_min = esp_get_minimum_free_heap_size();
    si->heap_largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    uint32_t sz = 0;
    esp_flash_get_size(NULL, &sz);
    si->flash_mb = sz / (1024 * 1024);
    si->uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    si->reset = reset_name(esp_reset_reason());
}
