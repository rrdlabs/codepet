#pragma once

#include "esp_err.h"

typedef struct {
    char summary[128];
    char dtstart[32];
    char dtend[32];
    int num_events;
} calendar_event_t;

esp_err_t calendar_svc_init(void);
esp_err_t calendar_svc_sync(calendar_event_t *events, int max_events, int *count);
