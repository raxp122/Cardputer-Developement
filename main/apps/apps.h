// apps.h - the built-in screens. A new app goes in BUILTIN of launcher.c (the home sorts them).
#pragma once
#include "ui.h"

extern const screen_t home_screen;
extern const screen_t apps_screen;      // apps on the microSD (sdapps.c)
extern const screen_t wifi_screen;
extern const screen_t update_screen;
extern const screen_t settings_screen;
extern const screen_t info_screen;
extern const screen_t keys_screen;
extern const screen_t grove_screen;     // Grove port A: I2C units
extern const screen_t store_screen;     // the app catalogue (store_app.c)

int sdapps_count(void);                 // folders in /sd/tessera/apps (-1: no microSD)

extern const screen_t search_screen;    // search.c
void search_open(const char *typed);    // the search, with what was typed on the home
void home_focus(int i);                 // the home shows app i of launcher.c
