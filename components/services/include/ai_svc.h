#pragma once

#include "esp_err.h"
#include <stdint.h>

typedef void (*ai_svc_response_cb_t)(const char *response);

esp_err_t ai_svc_init(void);
esp_err_t ai_svc_send(const char *prompt, ai_svc_response_cb_t cb);
