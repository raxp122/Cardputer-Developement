// store.h - the app catalogue: every release carries apps.txt (one line per app, core.h) and
// a package <id>.tpk per app (tools/pack_apps.py). Downloads run in a task of their own; the
// screen (apps/store_app.c) reads the state from its tick().
#pragma once
#include <stdbool.h>

typedef enum { STORE_IDLE, STORE_BUSY, STORE_DONE, STORE_ERROR } store_state_t;
typedef enum { STORE_JOB_FETCH, STORE_JOB_INSTALL } store_job_t;

bool store_fetch(void);                   // apps.txt -> STORE_FILE (false: already busy)
bool store_install(const char *id);       // <id>.tpk -> SD_APPS/<id>
store_state_t store_state(void);
store_job_t store_job(void);
int  store_progress(void);                // 0-100 while installing
const char *store_error(void);
void store_ack(void);                     // DONE / ERROR seen: back to IDLE
