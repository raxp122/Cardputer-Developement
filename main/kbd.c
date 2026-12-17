// kbd.c - see kbd.h. The 74HC138 selects one of 8 lines (A0-A2); the 7 inputs read low on the
// keys of that line. Mapping and repeat logic are in core.c.
#include "kbd.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"

static const int inputs[KBD_INPUTS] = {13, 15, 3, 4, 5, 6, 7};
static kbd_state_t st;
static bool g0_prev, g0_stable;

void kbd_init(void)
{
    gpio_config_t o = {
        .pin_bit_mask = (1ULL << PIN_KB_A0) | (1ULL << PIN_KB_A1) | (1ULL << PIN_KB_A2),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&o);
    uint64_t mask = 0;
    for (int i = 0; i < KBD_INPUTS; i++) mask |= 1ULL << inputs[i];
    gpio_config_t in = {.pin_bit_mask = mask, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    gpio_config(&in);
    kbd_state_init(&st);
}

static uint64_t scan(void)
{
    uint64_t raw = 0;
    for (int line = 0; line < KBD_LINES; line++) {
        gpio_set_level(PIN_KB_A0, line & 1);
        gpio_set_level(PIN_KB_A1, (line >> 1) & 1);
        gpio_set_level(PIN_KB_A2, (line >> 2) & 1);
        esp_rom_delay_us(3);   // let the decoder output and the pull-ups settle
        for (int i = 0; i < KBD_INPUTS; i++)
            if (gpio_get_level(inputs[i]) == 0) raw |= 1ULL << kbd_key_id(line, i);
    }
    return raw;
}

int kbd_poll(uint32_t now, key_ev_t *out, int max)
{
    int n = kbd_update(&st, scan(), now, out, max);
    // G0 button: the same two-scan debounce, one event when pressed
    bool g0 = board_btn_g0();
    if (g0 == g0_prev && g0 != g0_stable) {
        g0_stable = g0;
        if (g0 && n < max) out[n++] = (key_ev_t){.code = K_HOME, .kid = 255};
    }
    g0_prev = g0;
    return n;
}

uint64_t kbd_held(void) { return st.stable; }
