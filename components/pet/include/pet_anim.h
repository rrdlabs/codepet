#pragma once

#include "esp_err.h"
#include "pet_state.h"
#include "lvgl.h"

esp_err_t pet_anim_init(lv_obj_t *parent);
esp_err_t pet_anim_update(void);
esp_err_t pet_anim_set_state(pet_mood_t mood);
lv_obj_t *pet_anim_get_obj(void);
