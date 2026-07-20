#pragma once

#include "esp_err.h"

esp_err_t radio_svc_init(void);
esp_err_t radio_svc_play(const char *url);
esp_err_t radio_svc_stop(void);
