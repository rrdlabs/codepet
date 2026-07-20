#include "ui_media.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"

static const char *TAG = "ui_media";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA

static lv_obj_t *g_slider;
static lv_obj_t *g_vol_label;

static void slider_event_cb(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    int32_t val = lv_slider_get_value(slider);
    lv_label_set_text_fmt(g_vol_label, "Volume: %ld", (long)val);
}

lv_obj_t *ui_media_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_media_create");

    lv_obj_t *screen = lv_obj_create(parent);
    lv_obj_set_size(screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(screen, 0, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    /* Title */
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Media Control");
    lv_obj_set_style_text_color(title, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -80);

    /* Volume label */
    g_vol_label = lv_label_create(screen);
    lv_label_set_text(g_vol_label, "Volume: 50");
    lv_obj_set_style_text_color(g_vol_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(g_vol_label, &lv_font_montserrat_16, 0);
    lv_obj_align(g_vol_label, LV_ALIGN_CENTER, 0, -30);

    /* Volume slider */
    g_slider = lv_slider_create(screen);
    lv_obj_set_width(g_slider, SCREEN_W - 60);
    lv_obj_set_height(g_slider, 10);
    lv_obj_align(g_slider, LV_ALIGN_CENTER, 0, 10);
    lv_slider_set_range(g_slider, 0, 100);
    lv_slider_set_value(g_slider, 50, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_slider, lv_color_make(0x33, 0x33, 0x33), 0);
    lv_obj_set_style_bg_opa(g_slider, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(g_slider, lv_color_make(COLOR_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(g_slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(g_slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_add_event_cb(g_slider, slider_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    return screen;
}
