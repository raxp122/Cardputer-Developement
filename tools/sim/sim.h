// sim.h - shared by the simulator files
#pragma once
#include "apps.h"
#include "board.h"
#include "grove.h"
#include "i18n.h"
#include "kbd.h"
#include "lapp.h"
#include "store.h"
#include "ota.h"
#include "sd.h"
#include "settings.h"
#include "wifi_mgr.h"

typedef struct {
    int bat_mv;
    uint64_t held;
    wifi_state_t wifi;
    bool wifi_failed, scanning;
    wifi_ap_t aps[12];
    int n_aps;
    ota_state_t ota;
    int ota_prog;
    char ota_latest[16];
    bool sd;
    uint8_t grove[8];
    int n_grove;          // -1: bus stuck
    uint32_t now;         // board_ms()
} sim_state_t;
extern sim_state_t sim;
