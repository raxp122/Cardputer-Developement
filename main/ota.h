// ota.h - firmware updates: from the GitHub releases of this repository, or from a file on
// the microSD (SD_DIR "/update.bin"). Check and download run in their own task; the UI reads
// the state.
#pragma once
#include <stdbool.h>
#include "sd.h"

#define OTA_REPO "raxp122/Cardputer-Developement"
#define OTA_ASSET "tessera-app.bin"
#define OTA_SD_FILE SD_DIR "/update.bin"

typedef enum {
    OTA_IDLE,
    OTA_CHECKING,
    OTA_UP_TO_DATE,
    OTA_AVAILABLE,     // ota_latest() is newer
    OTA_DOWNLOADING,   // ota_progress() 0-100
    OTA_DONE,          // installed: the board restarts by itself
    OTA_ERROR,         // ota_error()
} ota_state_t;

void        ota_mark_valid(void);    // the new firmware works: cancel the automatic rollback
bool        ota_pending_verify(void);// running a new firmware not confirmed yet
void        ota_check(void);
void        ota_install(void);       // the latest release
void        ota_install_sd(void);    // OTA_SD_FILE
void        ota_auto_start(void);    // one check as soon as internet is there (if enabled)
ota_state_t ota_state(void);
int         ota_progress(void);
const char *ota_current(void);
const char *ota_latest(void);
const char *ota_error(void);
const char *ota_running_slot(void);  // "ota_0" / "ota_1"
