#pragma once

#include "esp_err.h"
#include "lvgl.h"

typedef void (*pet_input_cb_t)(void);

esp_err_t pet_input_init(lv_obj_t *surface);
esp_err_t pet_input_scan(void);
void pet_input_set_tap_cb(pet_input_cb_t cb);
