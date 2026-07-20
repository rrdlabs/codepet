#pragma once

#include "esp_err.h"

typedef void (*pet_ai_event_cb_t)(const char *event, void *data);

esp_err_t pet_ai_init(pet_ai_event_cb_t cb);
esp_err_t pet_ai_process(void);
