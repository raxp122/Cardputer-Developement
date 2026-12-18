// board.h - M5Stack Cardputer (first model, StampS3): pins, backlight, battery, G0 button.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// display ST7789V2 1.14" 240x135 (SPI3, 3-wire)
#define PIN_LCD_MOSI 35
#define PIN_LCD_SCLK 36
#define PIN_LCD_DC   34
#define PIN_LCD_CS   37
#define PIN_LCD_RST  33
#define PIN_LCD_BL   38
// keyboard: 74HC138 address lines and column inputs (core.h)
#define PIN_KB_A0 8
#define PIN_KB_A1 9
#define PIN_KB_A2 11
// microSD (SPI2)
#define PIN_SD_SCK  40
#define PIN_SD_MISO 39
#define PIN_SD_MOSI 14
#define PIN_SD_CS   12
// others
#define PIN_BAT_ADC 10   // half of the battery voltage
#define PIN_BTN_G0  0    // button on the StampS3 (also BOOT)
#define PIN_LED     21   // RGB LED of the StampS3 (WS2812)
#define PIN_SPK_BCLK 41  // NS4168 I2S amplifier
#define PIN_SPK_LRCK 43
#define PIN_SPK_DATA 42
#define PIN_MIC_DATA 46  // SPM1423 PDM microphone
#define PIN_MIC_CLK  43
#define PIN_IR_TX    44
#define PIN_GROVE_SDA 2
#define PIN_GROVE_SCL 1

void board_init(void);
void board_backlight(int pct);         // 0 = off, 1-100
void board_poll(void);                 // every ~100 ms: battery average
int  board_battery_mv(void);           // 0 if unknown
int  board_battery_pct(void);          // -1 if unknown
bool board_btn_g0(void);               // pressed now
uint32_t board_ms(void);

typedef struct {
    char version[32];
    char idf[24];
    char build[24];
    char slot[16];          // running partition
    char mac[18];
    uint32_t heap_free, heap_min, heap_largest;
    uint32_t flash_mb;
    uint32_t uptime_s;
    const char *reset;      // reason of the last restart
} sysinfo_t;
void board_sysinfo(sysinfo_t *si);
