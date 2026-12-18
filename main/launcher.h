// launcher.h - what the home and the search list: the built-in apps and the apps on the
// microSD together, in alphabetical order (name_cmp in core.c). The list is read again when an
// app is installed or removed, the microSD comes or goes, or the language changes.
#pragma once
#include <stddef.h>
#include "ui.h"

typedef struct {
    const char *name;                // in the language of the settings
    const icon_t *big, *small;       // NULL for an app on the microSD: its initial is drawn
    color_t color;
    const screen_t *scr;             // a built-in app
    const char *id;                  // an app on the microSD (lapp.c)
} launch_item_t;

// reads the list again if something changed; true if it did
bool launcher_refresh(void);
int  launcher_count(void);
const launch_item_t *launcher_item(int i);
// the index of the same app after a refresh (-1 if it is gone)
int  launcher_find(const char *id, const screen_t *scr);
void launcher_open(int i);
// one line under the name: state of Wi-Fi, version, description of the app...
void launcher_subtitle(int i, char *out, size_t n);
// the tile of an app centred on cx, cy: bright 0-255 (how lit it is); with_icon false: tile only
void launcher_tile(int cx, int cy, int size, int r, const launch_item_t *it, int bright, bool with_icon);
