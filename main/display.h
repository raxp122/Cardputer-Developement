// display.h - ST7789V2 panel; the framebuffer (gfx.h) is sent whole (~13 ms at 40 MHz)
#pragma once
#include <stdbool.h>
#include <stdint.h>

uint16_t *display_init(void);   // returns the framebuffer (DMA-capable internal RAM)
void display_flush(void);       // waits until the previous frame is sent, then sends this one
void display_sleep(bool sleep); // panel off (backlight is board.c)
