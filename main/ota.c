// ota.c - every push to main publishes a release (.github/workflows/build.yml) with
//   version.json       {"version":"0.1.N"}
//   tessera-app.bin    the application, written into the other OS slot
// The OS lives in ota_0 / ota_1. The third app partition ("guest", ota_2) is for a third-party
// firmware started from the microSD: esp_https_ota would pick it as "next" when running from
// ota_1, so the slot is chosen here and the image written with esp_ota_*.
// With the bootloader rollback on, a new firmware that never reaches ota_mark_valid()
// (crash, reboot loop) is replaced by the previous one at the next restart.
#include "ota.h"
#include "core.h"
#include "i18n.h"
#include "settings.h"
#include "ui.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ota";

#define URL_BASE    "https://github.com/" OTA_REPO "/releases/latest/download/"
#define URL_VERSION URL_BASE "version.json"
#define URL_APP     URL_BASE OTA_ASSET

static volatile ota_state_t state = OTA_IDLE;
static volatile int progress;
static bool busy;
static char latest[32], err_msg[80];
static volatile bool auto_on, auto_done;

ota_state_t ota_state(void) { return state; }
int ota_progress(void) { return progress; }
const char *ota_latest(void) { return latest; }
const char *ota_error(void) { return err_msg; }
const char *ota_current(void) { return esp_app_get_description()->version; }

const char *ota_running_slot(void)
{
    const esp_partition_t *p = esp_ota_get_running_partition();
    return p ? p->label : "?";
}

static void fail(const char *msg)
{
    snprintf(err_msg, sizeof(err_msg), "%s", msg);
    state = OTA_ERROR;
    ESP_LOGW(TAG, "%s", msg);
}

bool ota_pending_verify(void)
{
    esp_ota_img_states_t st;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK &&
           st == ESP_OTA_IMG_PENDING_VERIFY;
}

void ota_mark_valid(void)
{
    if (ota_pending_verify()) {
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "new firmware %s confirmed", ota_current());
    }
}

// the OS slot we are not running from
static const esp_partition_t *os_target(void)
{
    const esp_partition_t *run = esp_ota_get_running_partition();
    esp_partition_subtype_t want = (run && run->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0)
                                       ? ESP_PARTITION_SUBTYPE_APP_OTA_1
                                       : ESP_PARTITION_SUBTYPE_APP_OTA_0;
    return esp_partition_find_first(ESP_PARTITION_TYPE_APP, want, NULL);
}

/* ---------------- HTTP with redirects (GitHub -> objects.githubusercontent.com) ---------------- */

static esp_http_client_handle_t http_new(const char *url, int buf)
{
    esp_http_client_config_t c = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 20000,
        .buffer_size = buf,
        .buffer_size_tx = 2048,   // GitHub redirect URLs are long
        .keep_alive_enable = true,
    };
    return esp_http_client_init(&c);
}

// opens the request and follows redirects; returns the status code (-1 on network error)
static int http_open(esp_http_client_handle_t h, int64_t *len)
{
    for (int hop = 0; hop < 6; hop++) {
        if (esp_http_client_open(h, 0) != ESP_OK) return -1;
        *len = esp_http_client_fetch_headers(h);
        int st = esp_http_client_get_status_code(h);
        if (st == 301 || st == 302 || st == 303 || st == 307 || st == 308) {
            esp_http_client_flush_response(h, NULL);
            esp_http_client_set_redirection(h);
            esp_http_client_close(h);
            continue;
        }
        return st;
    }
    return -1;
}

static bool fetch_latest(void)
{
    esp_http_client_handle_t h = http_new(URL_VERSION, 2048);
    if (!h) { fail(T(S_ERR_MEMORY)); return false; }
    int64_t len = 0;
    int st = http_open(h, &len);
    char body[256];
    int n = 0;
    if (st == 200) {
        int r;
        while (n < (int)sizeof(body) - 1 && (r = esp_http_client_read(h, body + n, sizeof(body) - 1 - n)) > 0) n += r;
    }
    body[n] = 0;
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
    if (st < 0) { fail(T(S_ERR_GITHUB)); return false; }
    if (st == 404) { fail(T(S_ERR_NO_RELEASE)); return false; }
    if (st != 200) { snprintf(err_msg, sizeof(err_msg), "HTTP %d", st); state = OTA_ERROR; return false; }
    if (!json_get_str(body, "version", latest, sizeof(latest))) { fail("version.json?"); return false; }
    return true;
}

static void do_check(void)
{
    state = OTA_CHECKING;
    if (wifi_mgr_state() != WIFI_CONNECTED) { fail(T(S_ERR_NO_INTERNET)); return; }
    // right after connecting the first request can fail (DNS, clock not set for TLS yet)
    if (!fetch_latest()) {
        vTaskDelay(pdMS_TO_TICKS(3000));
        state = OTA_CHECKING;
        if (!fetch_latest()) return;
    }
    state = version_compare(latest, ota_current()) > 0 ? OTA_AVAILABLE : OTA_UP_TO_DATE;
    ESP_LOGI(TAG, "running %s, latest %s", ota_current(), latest);
}

/* ---------------- writing an image ---------------- */

typedef int (*read_fn)(void *ctx, char *buf, int len);   // >0 bytes, 0 end, <0 error

// checks the header (chip, project), writes the image into part, verifies it and makes it
// the boot partition. total: expected size (0 = unknown, for the progress bar).
static bool write_image(const esp_partition_t *part, read_fn rd, void *ctx, int total)
{
    const int BUF = 4096;
    char *buf = malloc(BUF);
    if (!buf) { fail(T(S_ERR_MEMORY)); return false; }
    // the first bytes: image header + first segment header + app description
    const int HDR = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t);
    int have = 0, r = 0;
    while (have < HDR && (r = rd(ctx, buf + have, BUF - have)) > 0) have += r;
    if (have < HDR) { free(buf); fail(T(S_ERR_DOWNLOAD)); return false; }
    const esp_image_header_t *ih = (const esp_image_header_t *)buf;
    const esp_app_desc_t *d = (const esp_app_desc_t *)(buf + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t));
    if (ih->magic != ESP_IMAGE_HEADER_MAGIC || ih->chip_id != ESP_CHIP_ID_ESP32S3 ||
        d->magic_word != ESP_APP_DESC_MAGIC_WORD ||
        strncmp(d->project_name, esp_app_get_description()->project_name, sizeof(d->project_name))) {
        free(buf);
        fail(T(S_ERR_WRONG_FW));
        return false;
    }
    if (total > (int)part->size) { free(buf); fail(T(S_ERR_TOO_BIG)); return false; }
    char ver[32];
    snprintf(ver, sizeof(ver), "%s", d->version);
    ESP_LOGI(TAG, "writing %s into %s", ver, part->label);
    esp_ota_handle_t oh;
    if (esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &oh) != ESP_OK) { free(buf); fail(T(S_ERR_FLASH)); return false; }
    int done = 0;
    bool ok = true;
    do {
        if (esp_ota_write(oh, buf, have) != ESP_OK) { ok = false; fail(T(S_ERR_FLASH)); break; }
        done += have;
        if (total > 0) progress = done * 100 / total;
        have = rd(ctx, buf, BUF);
    } while (have > 0);
    free(buf);
    if (ok && have < 0) { ok = false; fail(T(S_ERR_DOWNLOAD)); }
    if (ok && total > 0 && done != total) { ok = false; fail(T(S_ERR_DOWNLOAD)); }
    if (!ok) { esp_ota_abort(oh); return false; }
    if (esp_ota_end(oh) != ESP_OK) { fail(T(S_ERR_WRONG_FW)); return false; }   // hash / checksum
    if (esp_ota_set_boot_partition(part) != ESP_OK) { fail(T(S_ERR_FLASH)); return false; }
    progress = 100;
    snprintf(latest, sizeof(latest), "%s", ver);
    return true;
}

static int http_read(void *ctx, char *buf, int len)
{
    esp_http_client_handle_t h = ctx;
    int r = esp_http_client_read(h, buf, len);
    if (r == 0 && !esp_http_client_is_complete_data_received(h)) return -1;
    return r;
}

static int file_read(void *ctx, char *buf, int len)
{
    FILE *f = ctx;
    size_t r = fread(buf, 1, len, f);
    if (r == 0 && ferror(f)) return -1;
    return (int)r;
}

static void restart_soon(void)
{
    state = OTA_DONE;
    ESP_LOGI(TAG, "installed %s: restarting", latest);
    vTaskDelay(pdMS_TO_TICKS(2500));
    esp_restart();
}

static void do_install(void)
{
    if (wifi_mgr_state() != WIFI_CONNECTED) { fail(T(S_ERR_NO_INTERNET)); return; }
    const esp_partition_t *part = os_target();
    if (!part) { fail(T(S_ERR_FLASH)); return; }
    state = OTA_DOWNLOADING;
    progress = 0;
    esp_wifi_set_ps(WIFI_PS_NONE);   // full speed while downloading
    bool ok = false;
    for (int attempt = 1; attempt <= 3 && !ok; attempt++) {
        if (attempt > 1) { vTaskDelay(pdMS_TO_TICKS(2000)); state = OTA_DOWNLOADING; progress = 0; }
        esp_http_client_handle_t h = http_new(URL_APP, 4096);
        if (!h) { fail(T(S_ERR_MEMORY)); break; }
        int64_t len = 0;
        int st = http_open(h, &len);
        if (st == 200) {
            ok = write_image(part, http_read, h, len > 0 ? (int)len : 0);
        } else {
            fail(st == 404 ? T(S_ERR_NO_RELEASE) : T(S_ERR_DOWNLOAD));
        }
        esp_http_client_close(h);
        esp_http_client_cleanup(h);
        // a firmware that is not ours does not get better by trying again
        if (!ok && !strcmp(err_msg, T(S_ERR_WRONG_FW))) break;
    }
    esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
    if (ok) restart_soon();
}

static void do_install_sd(void)
{
    FILE *f = fopen(OTA_SD_FILE, "rb");
    if (!f) { fail(T(S_ERR_NO_FILE)); return; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    const esp_partition_t *part = os_target();
    state = OTA_DOWNLOADING;
    progress = 0;
    bool ok = part && write_image(part, file_read, f, (int)size);
    fclose(f);
    if (!part) fail(T(S_ERR_FLASH));
    if (ok) {
        // done: the file is renamed so it is not installed again by mistake
        remove(OTA_SD_FILE ".done");
        rename(OTA_SD_FILE, OTA_SD_FILE ".done");
        restart_soon();
    }
}

static void do_auto(void)
{
    while (wifi_mgr_state() != WIFI_CONNECTED) {
        if (!g_set.wifi_on || !g_set.ota_auto) { auto_on = false; return; }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
    vTaskDelay(pdMS_TO_TICKS(10000));   // let NTP and the rest of the start finish
    auto_on = false;
    if (wifi_mgr_state() != WIFI_CONNECTED) return;
    auto_done = true;
    if (state != OTA_IDLE || __atomic_exchange_n(&busy, true, __ATOMIC_ACQ_REL)) return;
    do_check();
    __atomic_store_n(&busy, false, __ATOMIC_RELEASE);
    if (state == OTA_AVAILABLE) {
        char t[96];
        snprintf(t, sizeof(t), T(S_OTA_TOAST), latest);
        ui_toast_async(t);
    } else if (state == OTA_ERROR) {
        state = OTA_IDLE;   // a failed automatic check is not shown as an error
    }
}

typedef enum { JOB_CHECK, JOB_INSTALL, JOB_INSTALL_SD, JOB_AUTO } job_t;

static void task(void *arg)
{
    job_t j = (job_t)(intptr_t)arg;
    if (j == JOB_CHECK) do_check();
    else if (j == JOB_INSTALL) do_install();
    else if (j == JOB_INSTALL_SD) do_install_sd();
    else do_auto();
    if (j != JOB_AUTO) __atomic_store_n(&busy, false, __ATOMIC_RELEASE);
    vTaskDelete(NULL);
}

static void run(job_t j)
{
    if (j != JOB_AUTO && __atomic_exchange_n(&busy, true, __ATOMIC_ACQ_REL)) return;
    if (xTaskCreate(task, "ota", 8192, (void *)(intptr_t)j, 3, NULL) != pdPASS) {
        if (j != JOB_AUTO) __atomic_store_n(&busy, false, __ATOMIC_RELEASE);
        fail(T(S_ERR_MEMORY));
    }
}

void ota_check(void) { run(JOB_CHECK); }
void ota_install(void) { run(JOB_INSTALL); }
void ota_install_sd(void) { run(JOB_INSTALL_SD); }
void ota_auto_start(void)
{
    if (!g_set.ota_auto || auto_on || auto_done) return;
    auto_on = true;
    run(JOB_AUTO);
}
