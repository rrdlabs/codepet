#pragma once

#include "esp_err.h"
#include "lvgl.h"

typedef enum {
    UI_SCREEN_HOME = 0,
    UI_SCREEN_PET,
    UI_SCREEN_CLOCK,
    UI_SCREEN_MUSIC,
    UI_SCREEN_AI_CHAT,
    UI_SCREEN_SETTINGS,
    UI_SCREEN_SPOTIFY,
    UI_SCREEN_GITHUB,
    UI_SCREEN_CALENDAR,
    UI_SCREEN_EMAIL,
    UI_SCREEN_TERMINAL,
    UI_SCREEN_MAX
} ui_screen_id_t;

esp_err_t ui_manager_init(lv_obj_t *parent);
esp_err_t ui_manager_switch_screen(ui_screen_id_t id);
esp_err_t ui_manager_update(void);
lv_obj_t *ui_manager_get_screen(ui_screen_id_t id);
