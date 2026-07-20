#include "ui_github.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include "github_svc.h"

static const char *TAG = "ui_github";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA
#define COLOR_DIM    0x88, 0x88, 0x88

static github_event_t s_events[10];
static int s_event_count = 0;

static lv_obj_t *s_event_list = NULL;
static lv_obj_t *s_status_label = NULL;

static void clear_event_list(void)
{
    uint32_t child_count = lv_obj_get_child_count(s_event_list);
    for (uint32_t i = child_count; i > 0; i--) {
        lv_obj_t *child = lv_obj_get_child(s_event_list, i - 1);
        if (child != s_status_label) {
            lv_obj_delete(child);
        }
    }
}

static void populate_events(void)
{
    clear_event_list();

    if (s_event_count == 0) {
        lv_label_set_text(s_status_label, "No events");
        lv_obj_clear_flag(s_status_label, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    lv_obj_add_flag(s_status_label, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < s_event_count; i++) {
        lv_obj_t *card = lv_obj_create(s_event_list);
        lv_obj_set_width(card, SCREEN_W - 30);
        lv_obj_set_height(card, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(card, lv_color_make(0x11, 0x11, 0x11), 0);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(card, 8, 0);
        lv_obj_set_style_border_width(card, 0, 0);
        lv_obj_set_style_pad_all(card, 10, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_grow(card, 0);

        lv_obj_t *repo_label = lv_label_create(card);
        lv_label_set_text(repo_label, s_events[i].repo);
        lv_obj_set_style_text_color(repo_label, lv_color_make(COLOR_ACCENT), 0);
        lv_obj_set_style_text_font(repo_label, &lv_font_montserrat_16, 0);
        lv_obj_set_width(repo_label, SCREEN_W - 50);

        lv_obj_t *msg_label = lv_label_create(card);
        lv_label_set_text(msg_label, s_events[i].message);
        lv_obj_set_style_text_color(msg_label, lv_color_white(), 0);
        lv_obj_set_style_text_font(msg_label, &lv_font_montserrat_14, 0);
        lv_obj_set_width(msg_label, SCREEN_W - 50);

        lv_obj_t *meta_label = lv_label_create(card);
        lv_label_set_text_fmt(meta_label, "%s  %s", s_events[i].author, s_events[i].time);
        lv_obj_set_style_text_color(meta_label, lv_color_make(COLOR_DIM), 0);
        lv_obj_set_style_text_font(meta_label, &lv_font_montserrat_14, 0);
    }
}

static void refresh_btn_event_cb(lv_event_t *e)
{
    (void)e;
    ESP_LOGI(TAG, "Refresh pressed");

    lv_label_set_text(s_status_label, "Loading...");
    lv_obj_clear_flag(s_status_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(s_event_list);

    s_event_count = 0;
    esp_err_t ret = github_svc_check(s_events, 10, &s_event_count);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "github_svc_check failed: %s", esp_err_to_name(ret));
        s_event_count = 0;
    }

    ESP_LOGI(TAG, "Got %d events", s_event_count);
    populate_events();
}

lv_obj_t *ui_github_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_github_create");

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
    lv_label_set_text(title, "GitHub");
    lv_obj_set_style_text_color(title, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_width(title, SCREEN_W);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(title, 16, 0);
    lv_obj_set_flex_grow(title, 0);

    /* Refresh button */
    lv_obj_t *refresh_btn = lv_button_create(screen);
    lv_obj_set_width(refresh_btn, SCREEN_W - 60);
    lv_obj_set_height(refresh_btn, 40);
    lv_obj_set_style_bg_color(refresh_btn, lv_color_make(0x33, 0x33, 0x33), 0);
    lv_obj_set_style_bg_opa(refresh_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(refresh_btn, 8, 0);
    lv_obj_set_style_border_width(refresh_btn, 0, 0);
    lv_obj_set_flex_grow(refresh_btn, 0);

    lv_obj_t *refresh_label = lv_label_create(refresh_btn);
    lv_label_set_text(refresh_label, "Refresh");
    lv_obj_set_style_text_color(refresh_label, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(refresh_label, &lv_font_montserrat_16, 0);
    lv_obj_center(refresh_label);
    lv_obj_add_event_cb(refresh_btn, refresh_btn_event_cb, LV_EVENT_CLICKED, NULL);

    /* Event list container */
    s_event_list = lv_obj_create(screen);
    lv_obj_set_width(s_event_list, SCREEN_W);
    lv_obj_set_flex_grow(s_event_list, 1);
    lv_obj_set_style_bg_color(s_event_list, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_event_list, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_event_list, 0, 0);
    lv_obj_set_style_pad_all(s_event_list, 8, 0);
    lv_obj_set_flex_flow(s_event_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_event_list, LV_DIR_VER);

    /* Status label (shown when no events or loading) */
    s_status_label = lv_label_create(s_event_list);
    lv_label_set_text(s_status_label, "Configure GitHub token in settings");
    lv_obj_set_style_text_color(s_status_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(s_status_label, &lv_font_montserrat_14, 0);
    lv_obj_set_width(s_status_label, SCREEN_W - 30);
    lv_obj_set_style_text_align(s_status_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(s_status_label, 40, 0);

    /* Fetch events on create */
    esp_err_t ret = github_svc_check(s_events, 10, &s_event_count);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "github_svc_check failed on create: %s", esp_err_to_name(ret));
        s_event_count = 0;
    } else {
        ESP_LOGI(TAG, "Got %d events on create", s_event_count);
    }
    populate_events();

    return screen;
}
