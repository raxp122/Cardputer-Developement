// net.c - see net.h
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include "esp_crt_bundle.h"

esp_http_client_handle_t net_http_new(const char *url, int buf)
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

int net_http_open(esp_http_client_handle_t h, int64_t *len)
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

int net_download(const char *url, const char *path, int max, volatile int *progress)
{
    if (progress) *progress = 0;
    esp_http_client_handle_t h = net_http_new(url, 2048);
    if (!h) return NET_ERR_MEMORY;
    int64_t len = 0;
    int st = net_http_open(h, &len);
    if (st == 200 && len > max) st = NET_ERR_TOO_BIG;
    if (st == 200) {
        char *buf = malloc(2048);
        FILE *f = buf ? fopen(path, "wb") : NULL;
        if (!buf) st = NET_ERR_MEMORY;
        else if (!f) st = NET_ERR_WRITE;
        int got = 0, r;
        while (st == 200 && (r = esp_http_client_read(h, buf, 2048)) > 0) {
            got += r;
            if (got > max) st = NET_ERR_TOO_BIG;
            else if (fwrite(buf, 1, r, f) != (size_t)r) st = NET_ERR_WRITE;
            if (progress && len > 0) *progress = (int)(got * 100 / len);
        }
        if (st == 200 && (!esp_http_client_is_complete_data_received(h) || (len > 0 && got != len)))
            st = NET_ERR_NETWORK;
        if (f && fclose(f) != 0 && st == 200) st = NET_ERR_WRITE;
        if (st != 200 && f) remove(path);
        free(buf);
    }
    esp_http_client_close(h);
    esp_http_client_cleanup(h);
    return st;
}
