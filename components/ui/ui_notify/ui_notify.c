#include "ui_notify.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "ui_notify";

#define SCREEN_W 368
#define TOAST_H  60
#define TOAST_Y  10

static lv_obj_t *g_parent;
static lv_obj_t *g_toast_panel;
static lv_obj_t *g_title_label;
static lv_obj_t *g_body_label;
static lv_timer_t *g_hide_timer;

static void hide_toast(lv_timer_t *timer)
{
    (void)timer;
    if (g_toast_panel && !lv_obj_has_flag(g_toast_panel, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(g_toast_panel, LV_OBJ_FLAG_HIDDEN);
    }
    if (g_hide_timer) {
        lv_timer_delete(g_hide_timer);
        g_hide_timer = NULL;
    }
}

esp_err_t ui_notify_init(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_notify_init");

    g_parent = parent;

    /* Toast panel — initially hidden, floats above other screens */
    g_toast_panel = lv_obj_create(parent);
    lv_obj_set_size(g_toast_panel, SCREEN_W - 20, TOAST_H);
    lv_obj_set_pos(g_toast_panel, 10, TOAST_Y);
    lv_obj_set_style_bg_color(g_toast_panel, lv_color_make(0x22, 0x22, 0x22), 0);
    lv_obj_set_style_bg_opa(g_toast_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(g_toast_panel, 8, 0);
    lv_obj_set_style_border_width(g_toast_panel, 1, 0);
    lv_obj_set_style_border_color(g_toast_panel, lv_color_make(0x00, 0xFF, 0xAA), 0);
    lv_obj_set_style_pad_all(g_toast_panel, 8, 0);
    lv_obj_clear_flag(g_toast_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g_toast_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(g_toast_panel);

    g_title_label = lv_label_create(g_toast_panel);
    lv_label_set_text(g_title_label, "");
    lv_obj_set_style_text_color(g_title_label, lv_color_make(0x00, 0xFF, 0xAA), 0);
    lv_obj_set_style_text_font(g_title_label, &lv_font_montserrat_14, 0);
    lv_obj_align(g_title_label, LV_ALIGN_TOP_LEFT, 0, 0);

    g_body_label = lv_label_create(g_toast_panel);
    lv_label_set_text(g_body_label, "");
    lv_obj_set_style_text_color(g_body_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(g_body_label, &lv_font_montserrat_14, 0);
    lv_obj_align(g_body_label, LV_ALIGN_TOP_LEFT, 0, 22);

    g_hide_timer = NULL;

    return ESP_OK;
}

esp_err_t ui_notify_show(const char *title, const char *body, uint32_t duration_ms)
{
    if (!g_toast_panel || !g_parent) {
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "show: %s - %s", title ? title : "", body ? body : "");

    bsp_display_lock(0);

    lv_label_set_text(g_title_label, title ? title : "");
    lv_label_set_text(g_body_label, body ? body : "");

    lv_obj_clear_flag(g_toast_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(g_toast_panel);

    /* Cancel any existing timer */
    if (g_hide_timer) {
        lv_timer_delete(g_hide_timer);
        g_hide_timer = NULL;
    }

    /* Auto-hide after duration */
    if (duration_ms > 0) {
        g_hide_timer = lv_timer_create(hide_toast, duration_ms, NULL);
        lv_timer_set_repeat_count(g_hide_timer, 1);
    }

    bsp_display_unlock();
    return ESP_OK;
}
