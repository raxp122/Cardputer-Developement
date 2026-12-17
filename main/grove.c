// grove.c - see grove.h
#include "grove.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

static const char *TAG = "grove";
static i2c_master_bus_handle_t bus;

#define DEV_MAX 4
static struct { uint8_t addr; i2c_master_dev_handle_t h; } devs[DEV_MAX];

bool grove_open(void)
{
    if (bus) return true;
    i2c_master_bus_config_t c = {
        .i2c_port = -1,
        .sda_io_num = GROVE_SDA,
        .scl_io_num = GROVE_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,   // the units have their own; these keep an empty port quiet
    };
    if (i2c_new_master_bus(&c, &bus) != ESP_OK) {
        ESP_LOGW(TAG, "no I2C bus");
        bus = NULL;
        return false;
    }
    return true;
}

void grove_close(void)
{
    if (!bus) return;
    for (int i = 0; i < DEV_MAX; i++)
        if (devs[i].h) { i2c_master_bus_rm_device(devs[i].h); devs[i].h = NULL; }
    i2c_del_master_bus(bus);
    bus = NULL;
}

int grove_scan(uint8_t *found, int max)
{
    if (!grove_open()) return -1;
    int n = 0;
    for (int a = 0x08; a <= 0x77 && n < max; a++) {
        esp_err_t r = i2c_master_probe(bus, a, 20);
        if (r == ESP_OK) found[n++] = (uint8_t)a;
        else if (r == ESP_ERR_TIMEOUT) {   // SDA or SCL held low: no point in going on
            i2c_master_bus_reset(bus);
            return -1;
        }
    }
    return n;
}

static i2c_master_dev_handle_t dev(uint8_t addr)
{
    if (!grove_open()) return NULL;
    int free_slot = -1;
    for (int i = 0; i < DEV_MAX; i++) {
        if (devs[i].h && devs[i].addr == addr) return devs[i].h;
        if (!devs[i].h && free_slot < 0) free_slot = i;
    }
    if (free_slot < 0) {   // all used: drop the first
        i2c_master_bus_rm_device(devs[0].h);
        devs[0].h = NULL;
        free_slot = 0;
    }
    i2c_device_config_t c = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 100000};
    if (i2c_master_bus_add_device(bus, &c, &devs[free_slot].h) != ESP_OK) return NULL;
    devs[free_slot].addr = addr;
    return devs[free_slot].h;
}

bool grove_write(uint8_t addr, const uint8_t *data, size_t len)
{
    i2c_master_dev_handle_t h = dev(addr);
    return h && i2c_master_transmit(h, data, len, 50) == ESP_OK;
}

bool grove_read(uint8_t addr, uint8_t *data, size_t len)
{
    i2c_master_dev_handle_t h = dev(addr);
    return h && i2c_master_receive(h, data, len, 50) == ESP_OK;
}

bool grove_write_read(uint8_t addr, const uint8_t *w, size_t wlen, uint8_t *r, size_t rlen)
{
    i2c_master_dev_handle_t h = dev(addr);
    return h && i2c_master_transmit_receive(h, w, wlen, r, rlen, 50) == ESP_OK;
}
