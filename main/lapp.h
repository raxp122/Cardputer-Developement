// lapp.h - runs an app of the microSD: SD_APPS/<id>/main.lua in a Lua 5.4 state of its own,
// with the TesseraOS API (gfx, app, fs, sys: docs/apps.md). One app at a time, in the UI task.
#pragma once
#include <stdbool.h>
#include <stddef.h>

// loads and starts the app, then shows it; on error a message tells why
void lapp_start(const char *id);
bool lapp_running(void);
// the running app asked to keep the screen on (app.awake): main.c turns it on and keeps it so
bool lapp_awake(void);
// bytes the running app holds (0 if none)
size_t lapp_mem(void);
