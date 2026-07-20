#include "ui_manager.h"
#include "ui_pet.h"
#include "ui_clock.h"
#include "ui_music.h"
#include "ui_media.h"
#include "ui_email.h"
#include "ui_calendar.h"
#include "ui_ai_chat.h"
#include "ui_spotify.h"
#include "ui_github.h"
#include "ui_settings.h"
#include "ui_notify.h"
#include "ui_terminal.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include <string.h>

static const char *TAG = "ui_manager";

#define SCREEN_W 368
#define SCREEN_H 448

static lv_obj_t *g_container;
static lv_obj_t *g_screens[UI_SCREEN_MAX];
static int g_current = UI_SCREEN_HOME;

esp_err_t ui_manager_init(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_manager_init");

    bsp_display_lock(0);

    g_container = lv_obj_create(parent);
    lv_obj_set_size(g_container, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_container, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_container, 0, 0);
    lv_obj_set_style_pad_all(g_container, 0, 0);
    lv_obj_center(g_container);

    memset(g_screens, 0, sizeof(g_screens));

    g_screens[UI_SCREEN_HOME]     = ui_pet_create(g_container);
    g_screens[UI_SCREEN_PET]      = ui_pet_create(g_container);
    g_screens[UI_SCREEN_CLOCK]    = ui_clock_create(g_container);
    g_screens[UI_SCREEN_MUSIC]    = ui_music_create(g_container);
    g_screens[UI_SCREEN_AI_CHAT]  = ui_ai_chat_create(g_container);
    g_screens[UI_SCREEN_SETTINGS] = ui_settings_create(g_container);
    g_screens[UI_SCREEN_SPOTIFY]  = ui_spotify_create(g_container);
    g_screens[UI_SCREEN_GITHUB]   = ui_github_create(g_container);
    g_screens[UI_SCREEN_CALENDAR] = ui_calendar_create(g_container);
    g_screens[UI_SCREEN_EMAIL]    = ui_email_create(g_container);
    g_screens[UI_SCREEN_TERMINAL] = ui_terminal_create(g_container);

    for (int i = 0; i < UI_SCREEN_MAX; i++) {
        if (g_screens[i]) {
            lv_obj_set_size(g_screens[i], SCREEN_W, SCREEN_H);
            if (i == UI_SCREEN_HOME) {
                lv_obj_clear_flag(g_screens[i], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(g_screens[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }

    g_current = UI_SCREEN_HOME;

    bsp_display_unlock();

    ESP_LOGI(TAG, "ui_manager_init done");
    return ESP_OK;
}

esp_err_t ui_manager_switch_screen(ui_screen_id_t id)
{
    if (id >= UI_SCREEN_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    if (id == g_current) {
        return ESP_OK;
    }

    ESP_LOGI(TAG, "switch_screen: %d -> %d", g_current, id);

    bsp_display_lock(0);

    if (g_screens[g_current]) {
        lv_obj_add_flag(g_screens[g_current], LV_OBJ_FLAG_HIDDEN);
    }

    g_current = id;

    if (g_screens[g_current]) {
        lv_obj_clear_flag(g_screens[g_current], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(g_screens[g_current], SCREEN_W, SCREEN_H);
    }

    bsp_display_unlock();
    return ESP_OK;
}

esp_err_t ui_manager_update(void)
{
    bsp_display_lock(0);

    ui_pet_update();
    ui_clock_update();

    bsp_display_unlock();
    return ESP_OK;
}

lv_obj_t *ui_manager_get_screen(ui_screen_id_t id)
{
    if (id >= UI_SCREEN_MAX) {
        return NULL;
    }
    return g_screens[id];
}
