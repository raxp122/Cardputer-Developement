// grove.h - the Grove port A (HY2.0-4P: GND, 5V, G2 = SDA, G1 = SCL) as an I2C bus.
// The bus exists only while an app uses it (grove_open / grove_close). With the Cardputer on
// battery the side switch must be on 5VOUT, or the unit gets no power.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GROVE_SDA 2
#define GROVE_SCL 1

bool grove_open(void);
void grove_close(void);
// addresses that answer (0x08-0x77) into found; returns how many, -1 if the bus is stuck
int  grove_scan(uint8_t *found, int max);
// register access for the drivers of the units (100 kHz)
bool grove_write(uint8_t addr, const uint8_t *data, size_t len);
bool grove_read(uint8_t addr, uint8_t *data, size_t len);
bool grove_write_read(uint8_t addr, const uint8_t *w, size_t wlen, uint8_t *r, size_t rlen);
