#pragma once

#include "esp_err.h"
#include "lvgl.h"

typedef void (*osk_key_cb_t)(const char *text, size_t len);
typedef void (*osk_special_cb_t)(const char *action);

esp_err_t osk_init(lv_obj_t *parent);
lv_obj_t *osk_get_obj(void);
void osk_set_key_callback(osk_key_cb_t cb);
void osk_set_special_callback(osk_special_cb_t cb);
void osk_show(void);
void osk_hide(void);
bool osk_is_visible(void);
