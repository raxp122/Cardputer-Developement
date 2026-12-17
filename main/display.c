// display.c - ST7789V2 1.14" (135x240 panel used in landscape, 240x135).
// Values from M5GFX for the Cardputer: offsets 52/40 on the portrait panel, rotation 1
// (MADCTL MV|MX), colours inverted, 40 MHz, SPI3 without MISO.
#include "display.h"
#include "board.h"
#include "gfx.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "display";
static esp_lcd_panel_handle_t panel;
static SemaphoreHandle_t done;
static uint16_t *fb;

static bool on_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(done, &woken);
    return woken == pdTRUE;
}

uint16_t *display_init(void)
{
    done = xSemaphoreCreateBinary();
    xSemaphoreGive(done);
    spi_bus_config_t bus = {
        .sclk_io_num = PIN_LCD_SCLK,
        .mosi_io_num = PIN_LCD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = SCR_W * 40 * 2,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t ioc = {
        .dc_gpio_num = PIN_LCD_DC,
        .cs_gpio_num = PIN_LCD_CS,
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 8,
        .on_color_trans_done = on_done,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &ioc, &io));
    esp_lcd_panel_dev_config_t pc = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &pc, &panel));
    esp_lcd_panel_reset(panel);
    esp_lcd_panel_init(panel);
    esp_lcd_panel_invert_color(panel, true);
    esp_lcd_panel_swap_xy(panel, true);
    esp_lcd_panel_mirror(panel, true, false);
    esp_lcd_panel_set_gap(panel, 40, 53);
    fb = heap_caps_calloc(SCR_W * SCR_H, sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!fb) ESP_LOGE(TAG, "no memory for the framebuffer");
    display_flush();   // black before the backlight comes on
    esp_lcd_panel_disp_on_off(panel, true);
    return fb;
}

void display_flush(void)
{
    if (!fb) return;
    // the transfer is split in chunks; "done" comes back once per chunk: wait for all of them
    // before giving the buffer back to the drawing code
    const int rows = 40;
    for (int y = 0; y < SCR_H; y += rows) {
        int h = SCR_H - y < rows ? SCR_H - y : rows;
        xSemaphoreTake(done, portMAX_DELAY);
        esp_lcd_panel_draw_bitmap(panel, 0, y, SCR_W, y + h, fb + y * SCR_W);
    }
    xSemaphoreTake(done, portMAX_DELAY);   // the last chunk has left the buffer
    xSemaphoreGive(done);
}

void display_sleep(bool sleep)
{
    if (panel) esp_lcd_panel_disp_sleep(panel, sleep);
}
