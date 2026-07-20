#include "ui_email.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include "email_svc.h"

static const char *TAG = "ui_email";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA
#define COLOR_DIM    0x88, 0x88, 0x88

static int s_unread_count = -1;
static bool s_configured = false;

static lv_obj_t *s_status_label = NULL;
static lv_obj_t *s_detail_label = NULL;

static void update_display(void)
{
    if (!s_configured) {
        lv_label_set_text(s_status_label, "Not configured");
        lv_label_set_text(s_detail_label, "Configure IMAP in settings");
        return;
    }

    if (s_unread_count < 0) {
        lv_label_set_text(s_status_label, "Unknown");
        lv_label_set_text(s_detail_label, "Tap Refresh to check");
        return;
    }

    if (s_unread_count == 0) {
        lv_label_set_text(s_status_label, "[OK]");
        lv_obj_set_style_text_color(s_status_label, lv_color_make(COLOR_ACCENT), 0);
        lv_label_set_text(s_detail_label, "Inbox clean");
    } else {
        lv_label_set_text_fmt(s_status_label, "%d", s_unread_count);
        lv_obj_set_style_text_color(s_status_label, lv_color_make(0xFF, 0x66, 0x33), 0);
        lv_label_set_text_fmt(s_detail_label, "%d unread messages", s_unread_count);
    }
}

static void refresh_btn_event_cb(lv_event_t *e)
{
    (void)e;
    ESP_LOGI(TAG, "Refresh pressed");

    lv_label_set_text(s_status_label, "...");
    lv_obj_set_style_text_color(s_status_label, lv_color_make(COLOR_DIM), 0);
    lv_label_set_text(s_detail_label, "Checking...");
    lv_obj_invalidate(lv_obj_get_parent(s_status_label));

    int count = 0;
    esp_err_t ret = email_svc_check(&count);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "email_svc_check failed: %s", esp_err_to_name(ret));
        s_configured = false;
    } else {
        s_configured = true;
        s_unread_count = count;
        ESP_LOGI(TAG, "Unread count: %d", s_unread_count);
    }

    update_display();
}

lv_obj_t *ui_email_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_email_create");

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
    lv_label_set_text(title, "Email");
    lv_obj_set_style_text_color(title, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_width(title, SCREEN_W);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_top(title, 16, 0);
    lv_obj_set_flex_grow(title, 0);

    /* Spacer */
    lv_obj_t *spacer1 = lv_obj_create(screen);
    lv_obj_set_width(spacer1, SCREEN_W);
    lv_obj_set_height(spacer1, 30);
    lv_obj_set_style_bg_opa(spacer1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer1, 0, 0);
    lv_obj_set_flex_grow(spacer1, 0);

    /* Status card */
    lv_obj_t *card = lv_obj_create(screen);
    lv_obj_set_width(card, SCREEN_W - 40);
    lv_obj_set_height(card, 120);
    lv_obj_set_style_bg_color(card, lv_color_make(0x11, 0x11, 0x11), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_grow(card, 0);

    s_status_label = lv_label_create(card);
    lv_label_set_text(s_status_label, "-");
    lv_obj_set_style_text_color(s_status_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(s_status_label, &lv_font_montserrat_32, 0);
    lv_obj_set_flex_grow(s_status_label, 0);

    s_detail_label = lv_label_create(card);
    lv_label_set_text(s_detail_label, "Tap Refresh to check");
    lv_obj_set_style_text_color(s_detail_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(s_detail_label, &lv_font_montserrat_14, 0);
    lv_obj_set_flex_grow(s_detail_label, 0);

    /* Refresh button */
    lv_obj_t *refresh_btn = lv_button_create(screen);
    lv_obj_set_width(refresh_btn, SCREEN_W - 60);
    lv_obj_set_height(refresh_btn, 44);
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

    /* Fetch on create */
    int count = 0;
    esp_err_t ret = email_svc_check(&count);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "email_svc_check failed on create: %s", esp_err_to_name(ret));
        s_configured = false;
    } else {
        s_configured = true;
        s_unread_count = count;
        ESP_LOGI(TAG, "Unread count on create: %d", s_unread_count);
    }
    update_display();

    return screen;
}
