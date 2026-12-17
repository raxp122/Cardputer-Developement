// sd.c - see sd.h
#include "sd.h"
#include "board.h"
#include <sys/stat.h>
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

static const char *TAG = "sd";
static sdmmc_card_t *card;
static bool bus_ready;
static uint32_t last_try;

bool sd_mounted(void) { return card != NULL; }

bool sd_mount(void)
{
    if (card) return true;
    uint32_t now = board_ms();
    if (last_try && now - last_try < 3000) return false;   // no card: do not retry at every frame
    last_try = now ? now : 1;
    if (!bus_ready) {
        spi_bus_config_t bus = {
            .mosi_io_num = PIN_SD_MOSI,
            .miso_io_num = PIN_SD_MISO,
            .sclk_io_num = PIN_SD_SCK,
            .quadwp_io_num = -1,
            .quadhd_io_num = -1,
            .max_transfer_sz = 4096,
        };
        if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;
        bus_ready = true;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI2_HOST;
    host.max_freq_khz = 20000;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.gpio_cs = PIN_SD_CS;
    slot.host_id = SPI2_HOST;
    esp_vfs_fat_sdmmc_mount_config_t mc = {
        .format_if_mount_failed = false,
        .max_files = 6,
        .allocation_unit_size = 16 * 1024,
    };
    esp_err_t r = esp_vfs_fat_sdspi_mount(SD_ROOT, &host, &slot, &mc, &card);
    if (r != ESP_OK) {
        card = NULL;
        ESP_LOGI(TAG, "no card (%s)", esp_err_to_name(r));
        return false;
    }
    mkdir(SD_DIR, 0775);
    mkdir(SD_APPS, 0775);
    ESP_LOGI(TAG, "mounted, %llu MB", (unsigned long long)card->csd.capacity * card->csd.sector_size / (1024 * 1024));
    return true;
}

void sd_unmount(void)
{
    if (!card) return;
    esp_vfs_fat_sdcard_unmount(SD_ROOT, card);
    card = NULL;
    last_try = 0;
}

bool sd_space(uint64_t *total, uint64_t *free_b)
{
    if (!card) return false;
    uint64_t t = 0, f = 0;
    if (esp_vfs_fat_info(SD_ROOT, &t, &f) != ESP_OK) return false;
    if (total) *total = t;
    if (free_b) *free_b = f;
    return true;
}
