#pragma once

#include "esp_err.h"
#include "lvgl.h"

esp_err_t img_decoder_init(void);
lv_obj_t *img_decoder_decode(lv_obj_t *parent, const uint8_t *data, size_t len);
