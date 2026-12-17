// kbd.h - keyboard matrix scan (and the G0 button as K_HOME)
#pragma once
#include <stdint.h>
#include "core.h"

void kbd_init(void);
// scans the matrix; returns the events of this scan (call every ~10 ms)
int kbd_poll(uint32_t now_ms, key_ev_t *out, int max);
uint64_t kbd_held(void);   // keys held now (bit = key id), for the key test
