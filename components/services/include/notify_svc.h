#pragma once

#include "esp_err.h"
#include <stdint.h>

#define NOTIFY_SVC_MAX_ENTRIES 16
#define NOTIFY_SVC_TITLE_LEN   48
#define NOTIFY_SVC_BODY_LEN   128

typedef struct {
    char title[NOTIFY_SVC_TITLE_LEN];
    char body[NOTIFY_SVC_BODY_LEN];
    uint32_t timestamp;
    bool unread;
} notify_entry_t;

esp_err_t notify_svc_init(void);
esp_err_t notify_svc_send(const char *title, const char *body);
int notify_svc_count_unread(void);
const notify_entry_t *notify_svc_get(int index);
esp_err_t notify_svc_mark_read(int index);
