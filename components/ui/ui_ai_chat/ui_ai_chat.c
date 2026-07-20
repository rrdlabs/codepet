#include "ui_ai_chat.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include "ai_svc.h"

static const char *TAG = "ui_ai_chat";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA
#define COLOR_DIM    0x88, 0x88, 0x88

static lv_obj_t *s_msg_area = NULL;
static lv_obj_t *s_textarea = NULL;

static void add_message(const char *text, bool is_user)
{
    if (!s_msg_area) return;

    lv_obj_t *bubble = lv_obj_create(s_msg_area);
    lv_obj_set_width(bubble, SCREEN_W - 50);
    lv_obj_set_height(bubble, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(bubble, 8, 0);
    lv_obj_set_style_border_width(bubble, 0, 0);
    lv_obj_set_style_pad_all(bubble, 10, 0);
    lv_obj_clear_flag(bubble, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_grow(bubble, 0);

    if (is_user) {
        lv_obj_set_style_bg_color(bubble, lv_color_make(0x00, 0x55, 0x44), 0);
        lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);
        lv_obj_set_style_text_align(bubble, LV_TEXT_ALIGN_RIGHT, 0);
    } else {
        lv_obj_set_style_bg_color(bubble, lv_color_make(0x1A, 0x1A, 0x1A), 0);
        lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);
    }

    lv_obj_t *msg_label = lv_label_create(bubble);
    lv_label_set_text(msg_label, text);
    lv_obj_set_style_text_color(msg_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(msg_label, &lv_font_montserrat_14, 0);
    lv_obj_set_width(msg_label, SCREEN_W - 70);
    lv_obj_set_style_text_align(msg_label, is_user ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);

    /* Auto-scroll to bottom */
    lv_obj_scroll_to_y(s_msg_area, LV_COORD_MAX, LV_ANIM_ON);
}

static void ai_response_cb(const char *response)
{
    ESP_LOGI(TAG, "AI response received");
    bsp_display_lock(0);
    add_message(response, false);
    bsp_display_unlock();
}

static void send_btn_event_cb(lv_event_t *e)
{
    (void)e;
    const char *text = lv_textarea_get_text(s_textarea);
    if (text == NULL || text[0] == '\0') {
        return;
    }

    ESP_LOGI(TAG, "Sending: %s", text);

    add_message(text, true);

    esp_err_t ret = ai_svc_send(text, ai_response_cb);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "ai_svc_send failed: %s", esp_err_to_name(ret));
        add_message("Failed to send message", false);
    }

    lv_textarea_set_text(s_textarea, "");
}

static void textarea_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        /* Dismiss keyboard on enter */
        lv_obj_clear_state(s_textarea, LV_STATE_FOCUSED);
    }
}

lv_obj_t *ui_ai_chat_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_ai_chat_create");

    lv_obj_t *screen = lv_obj_create(parent);
    lv_obj_set_size(screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(screen, 0, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);

    /* Header */
    lv_obj_t *header = lv_obj_create(screen);
    lv_obj_set_width(header, SCREEN_W);
    lv_obj_set_height(header, 48);
    lv_obj_set_style_bg_color(header, lv_color_make(0x11, 0x11, 0x11), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_grow(header, 0);

    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, "AI Assistant");
    lv_obj_set_style_text_color(title, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_center(title);

    /* Message area - scrollable, fills remaining space */
    s_msg_area = lv_obj_create(screen);
    lv_obj_set_width(s_msg_area, SCREEN_W);
    lv_obj_set_flex_grow(s_msg_area, 1);
    lv_obj_set_style_bg_color(s_msg_area, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_msg_area, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_msg_area, 0, 0);
    lv_obj_set_style_pad_all(s_msg_area, 12, 0);
    lv_obj_set_flex_flow(s_msg_area, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_msg_area, LV_DIR_VER);
    lv_obj_set_scroll_snap_y(s_msg_area, LV_SCROLL_SNAP_CENTER);

    /* Welcome message */
    add_message("Hi! I'm your digital pet companion.", false);

    /* Input bar at bottom */
    lv_obj_t *input_bar = lv_obj_create(screen);
    lv_obj_set_width(input_bar, SCREEN_W);
    lv_obj_set_height(input_bar, 56);
    lv_obj_set_style_bg_color(input_bar, lv_color_make(0x1A, 0x1A, 0x1A), 0);
    lv_obj_set_style_bg_opa(input_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(input_bar, 0, 0);
    lv_obj_set_style_pad_all(input_bar, 4, 0);
    lv_obj_clear_flag(input_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_grow(input_bar, 0);
    lv_obj_set_flex_flow(input_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(input_bar, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    /* Textarea */
    s_textarea = lv_textarea_create(input_bar);
    lv_obj_set_width(s_textarea, SCREEN_W - 80);
    lv_obj_set_height(s_textarea, 40);
    lv_textarea_set_one_line(s_textarea, true);
    lv_textarea_set_placeholder_text(s_textarea, "Type a message...");
    lv_obj_set_style_bg_color(s_textarea, lv_color_make(0x22, 0x22, 0x22), 0);
    lv_obj_set_style_bg_opa(s_textarea, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(s_textarea, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_textarea, &lv_font_montserrat_14, 0);
    lv_obj_set_style_border_color(s_textarea, lv_color_make(0x44, 0x44, 0x44), 0);
    lv_obj_set_style_border_width(s_textarea, 1, 0);
    lv_obj_set_style_radius(s_textarea, 8, 0);
    lv_obj_set_style_pad_all(s_textarea, 8, 0);
    lv_obj_add_event_cb(s_textarea, textarea_event_cb, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(s_textarea, textarea_event_cb, LV_EVENT_CANCEL, NULL);

    /* Send button */
    lv_obj_t *send_btn = lv_button_create(input_bar);
    lv_obj_set_size(send_btn, 56, 40);
    lv_obj_set_style_bg_color(send_btn, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(send_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(send_btn, 8, 0);
    lv_obj_set_style_border_width(send_btn, 0, 0);

    lv_obj_t *send_label = lv_label_create(send_btn);
    lv_label_set_text(send_label, "Send");
    lv_obj_set_style_text_color(send_label, lv_color_black(), 0);
    lv_obj_set_style_text_font(send_label, &lv_font_montserrat_14, 0);
    lv_obj_center(send_label);
    lv_obj_add_event_cb(send_btn, send_btn_event_cb, LV_EVENT_CLICKED, NULL);

    return screen;
}
