#pragma once

#include "esp_err.h"
#include "lvgl.h"

#define UI_NOTIFY_MAX_LEN 128

esp_err_t ui_notify_init(lv_obj_t *parent);
esp_err_t ui_notify_show(const char *title, const char *body, uint32_t duration_ms);
