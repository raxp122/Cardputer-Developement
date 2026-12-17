// sd.h - microSD on SPI, FAT, mounted at /sd
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifndef SD_ROOT
#define SD_ROOT "/sd"                         // the simulator mounts a folder of its own
#endif
#define SD_DIR  SD_ROOT "/tessera"            // everything of the OS lives here
#define SD_APPS SD_DIR "/apps"                // one folder per app (ROADMAP.md, phase 2)

bool sd_mount(void);       // retried when a screen needs it (the card can be inserted later)
void sd_unmount(void);
bool sd_mounted(void);
bool sd_space(uint64_t *total, uint64_t *free_b);
