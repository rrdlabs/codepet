#include "ui_settings.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include "board_hw.h"
#include "wifi_prov.h"

static const char *TAG = "ui_settings";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA
#define COLOR_DIM    0x88, 0x88, 0x88

extern board_hw_ctx_t g_board;

static lv_obj_t *g_brightness_slider;
static lv_obj_t *g_brightness_label;

static void brightness_event_cb(lv_event_t *e)
{
    lv_obj_t *slider = lv_event_get_target(e);
    int32_t val = lv_slider_get_value(slider);
    board_hw_set_brightness(&g_board, (uint8_t)val);
    lv_label_set_text_fmt(g_brightness_label, "Brightness: %ld", (long)val);
    ESP_LOGI(TAG, "brightness set to %ld", (long)val);
}

static void wifi_btn_event_cb(lv_event_t *e)
{
    (void)e;
    ESP_LOGI(TAG, "WiFi provisioning restarted");
    wifi_prov_start();
}

lv_obj_t *ui_settings_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_settings_create");

    lv_obj_t *screen = lv_obj_create(parent);
    lv_obj_set_size(screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(screen, 0, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(screen, LV_DIR_VER);

    /* Title */
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Settings");
    lv_obj_set_style_text_color(title, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_width(title, SCREEN_W);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(title, 16, 0);
    lv_obj_set_flex_grow(title, 0);

    /* Spacer */
    lv_obj_t *spacer1 = lv_obj_create(screen);
    lv_obj_set_width(spacer1, SCREEN_W);
    lv_obj_set_height(spacer1, 20);
    lv_obj_set_style_bg_opa(spacer1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer1, 0, 0);
    lv_obj_set_flex_grow(spacer1, 0);

    /* Brightness section */
    lv_obj_t *bright_section = lv_obj_create(screen);
    lv_obj_set_width(bright_section, SCREEN_W - 30);
    lv_obj_set_height(bright_section, 80);
    lv_obj_set_style_bg_color(bright_section, lv_color_make(0x11, 0x11, 0x11), 0);
    lv_obj_set_style_bg_opa(bright_section, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bright_section, 8, 0);
    lv_obj_set_style_border_width(bright_section, 0, 0);
    lv_obj_set_style_pad_all(bright_section, 12, 0);
    lv_obj_clear_flag(bright_section, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_grow(bright_section, 0);

    g_brightness_label = lv_label_create(bright_section);
    lv_label_set_text(g_brightness_label, "Brightness: 128");
    lv_obj_set_style_text_color(g_brightness_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(g_brightness_label, &lv_font_montserrat_14, 0);
    lv_obj_align(g_brightness_label, LV_ALIGN_TOP_LEFT, 0, 0);

    g_brightness_slider = lv_slider_create(bright_section);
    lv_obj_set_width(g_brightness_slider, SCREEN_W - 70);
    lv_obj_set_height(g_brightness_slider, 8);
    lv_obj_align(g_brightness_slider, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_slider_set_range(g_brightness_slider, 10, 255);
    lv_slider_set_value(g_brightness_slider, 128, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_brightness_slider, lv_color_make(0x33, 0x33, 0x33), 0);
    lv_obj_set_style_bg_opa(g_brightness_slider, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(g_brightness_slider, lv_color_make(COLOR_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(g_brightness_slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_brightness_slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(g_brightness_slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_add_event_cb(g_brightness_slider, brightness_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    /* Spacer */
    lv_obj_t *spacer2 = lv_obj_create(screen);
    lv_obj_set_width(spacer2, SCREEN_W);
    lv_obj_set_height(spacer2, 12);
    lv_obj_set_style_bg_opa(spacer2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer2, 0, 0);
    lv_obj_set_flex_grow(spacer2, 0);

    /* WiFi Reset button */
    lv_obj_t *wifi_btn = lv_button_create(screen);
    lv_obj_set_width(wifi_btn, SCREEN_W - 60);
    lv_obj_set_height(wifi_btn, 44);
    lv_obj_set_style_bg_color(wifi_btn, lv_color_make(0x33, 0x33, 0x33), 0);
    lv_obj_set_style_bg_opa(wifi_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(wifi_btn, 8, 0);
    lv_obj_set_style_border_width(wifi_btn, 0, 0);
    lv_obj_set_flex_grow(wifi_btn, 0);

    lv_obj_t *wifi_label = lv_label_create(wifi_btn);
    lv_label_set_text(wifi_label, "WiFi Reset");
    lv_obj_set_style_text_color(wifi_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(wifi_label, &lv_font_montserrat_16, 0);
    lv_obj_center(wifi_label);
    lv_obj_add_event_cb(wifi_btn, wifi_btn_event_cb, LV_EVENT_CLICKED, NULL);

    /* Spacer */
    lv_obj_t *spacer3 = lv_obj_create(screen);
    lv_obj_set_width(spacer3, SCREEN_W);
    lv_obj_set_height(spacer3, 12);
    lv_obj_set_style_bg_opa(spacer3, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer3, 0, 0);
    lv_obj_set_flex_grow(spacer3, 0);

    /* About */
    lv_obj_t *about = lv_label_create(screen);
    lv_label_set_text(about, "PetPal v1.0");
    lv_obj_set_style_text_color(about, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(about, &lv_font_montserrat_14, 0);
    lv_obj_set_width(about, SCREEN_W);
    lv_obj_set_style_text_align(about, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_flex_grow(about, 0);

    return screen;
}
