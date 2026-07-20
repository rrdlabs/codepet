#pragma once

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char type[32];
    char repo[128];
    char message[256];
} github_event_t;

esp_err_t github_svc_init(void);
esp_err_t github_svc_check(github_event_t *events, uint32_t max_events, uint32_t *count);

#ifdef __cplusplus
}
#endif
