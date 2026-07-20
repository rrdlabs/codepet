#include "ui_pet.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include "board_hw.h"
#include "pet_anim.h"
#include "pet_input.h"
#include "pet_state.h"

#include <time.h>
#include <string.h>
#include <stdio.h>

static const char *TAG = "ui_pet";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA
#define COLOR_DIM    0x88, 0x88, 0x88

extern board_hw_ctx_t g_board;

static lv_obj_t *g_pet_screen;
static lv_obj_t *g_time_label;
static lv_obj_t *g_battery_label;
static lv_obj_t *g_mood_label;
static bool g_initialized = false;

static void create_ui(lv_obj_t *parent)
{
    g_pet_screen = lv_obj_create(parent);
    lv_obj_set_size(g_pet_screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_pet_screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_pet_screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_pet_screen, 0, 0);
    lv_obj_set_style_pad_all(g_pet_screen, 0, 0);

    /* Pet animation area — top half */
    lv_obj_t *pet_area = lv_obj_create(g_pet_screen);
    lv_obj_set_size(pet_area, SCREEN_W, SCREEN_H / 2);
    lv_obj_set_pos(pet_area, 0, 0);
    lv_obj_set_style_bg_color(pet_area, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(pet_area, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(pet_area, 0, 0);
    lv_obj_set_style_pad_all(pet_area, 0, 0);
    lv_obj_clear_flag(pet_area, LV_OBJ_FLAG_SCROLLABLE);

    pet_anim_init(pet_area);
    pet_input_init(pet_area);

    /* Clock label — middle */
    g_time_label = lv_label_create(g_pet_screen);
    lv_label_set_text(g_time_label, "00:00");
    lv_obj_set_style_text_color(g_time_label, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(g_time_label, &lv_font_montserrat_32, 0);
    lv_obj_align(g_time_label, LV_ALIGN_CENTER, 0, 60);

    /* Bottom area: battery + mood */
    g_battery_label = lv_label_create(g_pet_screen);
    lv_label_set_text(g_battery_label, "BAT: ---%");
    lv_obj_set_style_text_color(g_battery_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(g_battery_label, &lv_font_montserrat_16, 0);
    lv_obj_align(g_battery_label, LV_ALIGN_BOTTOM_LEFT, 20, -30);

    g_mood_label = lv_label_create(g_pet_screen);
    lv_label_set_text(g_mood_label, "Mood: ---");
    lv_obj_set_style_text_color(g_mood_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(g_mood_label, &lv_font_montserrat_16, 0);
    lv_obj_align(g_mood_label, LV_ALIGN_BOTTOM_RIGHT, -20, -30);

    g_initialized = true;
}

lv_obj_t *ui_pet_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_pet_create");
    create_ui(parent);
    return g_pet_screen;
}

void ui_pet_update(void)
{
    if (!g_pet_screen || !g_initialized) {
        return;
    }

    /* Update clock */
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    lv_label_set_text(g_time_label, buf);

    /* Update battery */
    uint32_t bat_mv = board_hw_get_battery_mv(&g_board);
    uint8_t bat_pct = (bat_mv > 4200) ? 100 :
                      (bat_mv > 3700) ? (uint8_t)((bat_mv - 3700) * 100 / 500) : 0;
    lv_label_set_text_fmt(g_battery_label, "BAT: %d%%", bat_pct);

    /* Update mood */
    const char *mood_name = pet_state_get_mood_name();
    lv_label_set_text_fmt(g_mood_label, "Mood: %s", mood_name ? mood_name : "---");

    /* Update pet animation */
    pet_anim_update();
}
