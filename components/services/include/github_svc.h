#pragma once

#include "esp_err.h"

typedef struct {
    char repo[64];
    char message[128];
    char author[32];
    char time[32];
} github_event_t;

esp_err_t github_svc_init(void);
esp_err_t github_svc_check(github_event_t *events, int max_events, int *count);
