// net.h - HTTPS from GitHub (releases redirect to objects.githubusercontent.com): used by the
// updates (ota.c) and the app catalogue (store.c). Blocking: call from a task of their own.
#pragma once
#include <stdint.h>
#include "esp_http_client.h"

// a client for url with buf bytes of receive buffer (the certificate bundle attached)
esp_http_client_handle_t net_http_new(const char *url, int buf);
// opens the request following redirects; status code, -1 on network error. *len: Content-Length
int net_http_open(esp_http_client_handle_t h, int64_t *len);

enum { NET_ERR_NETWORK = -1, NET_ERR_TOO_BIG = -2, NET_ERR_WRITE = -3, NET_ERR_MEMORY = -4 };
// url -> file at path (written whole or removed). 200 when done, another HTTP status or a
// NET_ERR_*. progress (optional): 0-100 while the file comes.
int net_download(const char *url, const char *path, int max, volatile int *progress);
