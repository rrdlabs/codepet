#pragma once

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char summary[128];
    char dtstart[64];
    char dtend[64];
} calendar_event_t;

esp_err_t calendar_svc_init(void);
esp_err_t calendar_svc_sync(calendar_event_t *events, uint32_t max_events, uint32_t *count);

#ifdef __cplusplus
}
#endif
