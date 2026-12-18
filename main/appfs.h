// appfs.h - the apps on the microSD: one folder each in /sd/tessera/apps/<id> with
//   app.json   {"name": "...", "name_it": "...", "description": "...", "description_it": "...",
//               "version": "1.0"}
//   main.lua   the code (lapp.c)
//   ...        files of the app (written by the package) and its data (written by the app)
// Plain stdio: the simulator uses it as it is.
#pragma once
#include <stdbool.h>
#include "core.h"

#define APP_MAX 32

typedef struct {
    char id[25];
    char name[32];       // in the language of the settings
    char desc[72];
    char version[16];
    bool wifi;           // "wifi": true: the Wi-Fi stays on while it runs (otherwise paused)
} app_info_t;

// reads app.json of an installed app (the id as name when the file is missing). False if the
// folder does not exist.
bool app_info(const char *id, app_info_t *out);
// folders of apps, without reading them; -1 without a microSD
int  app_count(void);
// installed apps sorted by name; -1 without a microSD
int  app_list(app_info_t *out, int max);
// path of a file of an app: SD_APPS/<id>/<name>
void app_path(char *out, size_t n, const char *id, const char *name);

// a package (.tpk) at path -> SD_APPS/<id>/: checked whole first, then written over the old
// files (the data the app saved stays). Files written or a TPK_ERR_*.
int  app_install(const char *path, const char *id);
// removes the folder of an app with everything in it
bool app_remove(const char *id);
// grows at every install and removal: the launcher reads the apps again when it changes
int  app_generation(void);

// the catalogue as saved on the microSD (store.c downloads it): items read, -1 if missing
#define STORE_FILE SD_DIR "/store.txt"
#define STORE_TPK  SD_DIR "/download.tpk"
int  store_read(store_item_t *items, int max);
// name and description of a catalogue entry in the language of the settings
const char *store_name(const store_item_t *it);
const char *store_desc(const store_item_t *it);
