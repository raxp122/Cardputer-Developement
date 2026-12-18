// store.c - see store.h
#include "store.h"
#include "appfs.h"
#include "i18n.h"
#include "net.h"
#include "ota.h"
#include "sd.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "store";

#define URL_BASE "https://github.com/" OTA_REPO "/releases/latest/download/"

static volatile store_state_t state = STORE_IDLE;
static volatile store_job_t job;
static volatile int progress;
static char err_msg[80];
static char job_id[25];

store_state_t store_state(void) { return state; }
store_job_t store_job(void) { return job; }
int store_progress(void) { return progress; }
const char *store_error(void) { return err_msg; }
void store_ack(void) { if (state == STORE_DONE || state == STORE_ERROR) state = STORE_IDLE; }

static void fail(const char *msg)
{
    snprintf(err_msg, sizeof(err_msg), "%s", msg);
    ESP_LOGW(TAG, "%s", msg);
    state = STORE_ERROR;
}

static bool download(const char *url, const char *path, int max)
{
    int st = net_download(url, path, max, &progress);
    if (st == 200) return true;
    if (st == NET_ERR_WRITE) fail(T(S_STORE_ERR_SD));
    else if (st == NET_ERR_MEMORY) fail(T(S_ERR_MEMORY));
    else if (st == NET_ERR_TOO_BIG) fail(T(S_STORE_ERR_PKG));
    else if (st == 404) fail(T(S_ERR_NO_RELEASE));
    else if (st < 0) fail(T(S_ERR_GITHUB));
    else { snprintf(err_msg, sizeof(err_msg), "HTTP %d", st); state = STORE_ERROR; }
    return false;
}

static void task(void *arg)
{
    (void)arg;
    char url[160];
    if (job == STORE_JOB_FETCH) {
        if (download(URL_BASE "apps.txt", SD_DIR "/store.new", 16 * 1024)) {
            remove(STORE_FILE);
            if (rename(SD_DIR "/store.new", STORE_FILE) == 0) state = STORE_DONE;
            else fail(T(S_STORE_ERR_SD));
        }
    } else {
        snprintf(url, sizeof(url), URL_BASE "%s.tpk", job_id);
        if (download(url, STORE_TPK, TPK_MAX_TOTAL + 64 * 1024)) {
            int r = app_install(STORE_TPK, job_id);
            remove(STORE_TPK);
            if (r > 0) { ESP_LOGI(TAG, "%s: %d files", job_id, r); state = STORE_DONE; }
            else fail(T(r == TPK_ERR_WRITE ? S_STORE_ERR_SD : S_STORE_ERR_PKG));
        }
    }
    vTaskDelete(NULL);
}

static bool start(store_job_t j)
{
    if (state == STORE_BUSY) return false;
    err_msg[0] = 0;
    progress = 0;
    if (!sd_mount()) { fail(T(S_APPS_NO_SD)); return true; }
    if (wifi_mgr_state() != WIFI_CONNECTED) { fail(T(S_ERR_NO_INTERNET)); return true; }
    if (ota_state() == OTA_DOWNLOADING) { fail(T(S_STORE_BUSY)); return true; }
    mkdir(SD_DIR, 0775);   // a new card
    job = j;
    state = STORE_BUSY;
    // TLS needs a big stack; the buffers come from the heap
    if (xTaskCreate(task, "store", 6144, NULL, 4, NULL) != pdPASS) fail(T(S_ERR_MEMORY));
    return true;
}

bool store_fetch(void) { return start(STORE_JOB_FETCH); }

bool store_install(const char *id)
{
    if (state == STORE_BUSY || !app_id_ok(id)) return false;
    snprintf(job_id, sizeof(job_id), "%s", id);
    return start(STORE_JOB_INSTALL);
}
