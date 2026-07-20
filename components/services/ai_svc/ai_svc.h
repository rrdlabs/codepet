#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ai_response_cb_t)(const char *response);

esp_err_t ai_svc_init(void);
esp_err_t ai_svc_send(const char *prompt, ai_response_cb_t cb);

#ifdef __cplusplus
}
#endif
