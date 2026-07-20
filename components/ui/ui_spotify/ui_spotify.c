#include "ui_spotify.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include "spotify_svc.h"

static const char *TAG = "ui_spotify";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA
#define COLOR_DIM    0x88, 0x88, 0x88

static lv_obj_t *s_status_label = NULL;
static lv_obj_t *s_track_label = NULL;
static lv_obj_t *s_artist_label = NULL;
static lv_obj_t *s_connect_btn = NULL;
static lv_obj_t *s_connect_label = NULL;

static void connect_btn_event_cb(lv_event_t *e)
{
    (void)e;
    ESP_LOGI(TAG, "Connect pressed");

    lv_label_set_text(s_connect_label, "Connecting...");
    lv_obj_set_style_bg_color(s_connect_btn, lv_color_make(0x22, 0x22, 0x22), 0);
    lv_obj_invalidate(s_connect_btn);

    esp_err_t ret = spotify_svc_connect();
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "Connected to Spotify");
        lv_label_set_text(s_status_label, "Connected");
        lv_obj_set_style_text_color(s_status_label, lv_color_make(COLOR_ACCENT), 0);
        lv_label_set_text(s_track_label, "No track playing");
        lv_label_set_text(s_artist_label, "-");
        lv_label_set_text(s_connect_label, "Connected");
        lv_obj_set_style_bg_color(s_connect_btn, lv_color_make(0x00, 0x44, 0x33), 0);
    } else {
        ESP_LOGW(TAG, "Spotify connect failed: %s", esp_err_to_name(ret));
        lv_label_set_text(s_status_label, "Connection failed");
        lv_obj_set_style_text_color(s_status_label, lv_color_make(0xFF, 0x44, 0x44), 0);
        lv_label_set_text(s_track_label, "");
        lv_label_set_text(s_artist_label, "");
        lv_label_set_text(s_connect_label, "Retry");
        lv_obj_set_style_bg_color(s_connect_btn, lv_color_make(0x33, 0x33, 0x33), 0);
    }
}

lv_obj_t *ui_spotify_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_spotify_create");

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
    lv_label_set_text(title, "Spotify");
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

    /* Status label */
    s_status_label = lv_label_create(screen);
    lv_label_set_text(s_status_label, "Not connected");
    lv_obj_set_style_text_color(s_status_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(s_status_label, &lv_font_montserrat_16, 0);
    lv_obj_set_width(s_status_label, SCREEN_W);
    lv_obj_set_style_text_align(s_status_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_flex_grow(s_status_label, 0);

    /* Now playing card */
    lv_obj_t *card = lv_obj_create(screen);
    lv_obj_set_width(card, SCREEN_W - 40);
    lv_obj_set_height(card, 100);
    lv_obj_set_style_bg_color(card, lv_color_make(0x11, 0x11, 0x11), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_grow(card, 0);

    s_track_label = lv_label_create(card);
    lv_label_set_text(s_track_label, "");
    lv_obj_set_style_text_color(s_track_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_track_label, &lv_font_montserrat_16, 0);
    lv_obj_set_width(s_track_label, SCREEN_W - 80);
    lv_obj_set_style_text_align(s_track_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_flex_grow(s_track_label, 0);

    s_artist_label = lv_label_create(card);
    lv_label_set_text(s_artist_label, "");
    lv_obj_set_style_text_color(s_artist_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(s_artist_label, &lv_font_montserrat_14, 0);
    lv_obj_set_width(s_artist_label, SCREEN_W - 80);
    lv_obj_set_style_text_align(s_artist_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_flex_grow(s_artist_label, 0);

    /* Spacer */
    lv_obj_t *spacer2 = lv_obj_create(screen);
    lv_obj_set_width(spacer2, SCREEN_W);
    lv_obj_set_height(spacer2, 20);
    lv_obj_set_style_bg_opa(spacer2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(spacer2, 0, 0);
    lv_obj_set_flex_grow(spacer2, 0);

    /* Connect button */
    s_connect_btn = lv_button_create(screen);
    lv_obj_set_width(s_connect_btn, SCREEN_W - 60);
    lv_obj_set_height(s_connect_btn, 48);
    lv_obj_set_style_bg_color(s_connect_btn, lv_color_make(0x33, 0x33, 0x33), 0);
    lv_obj_set_style_bg_opa(s_connect_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_connect_btn, 8, 0);
    lv_obj_set_style_border_width(s_connect_btn, 0, 0);
    lv_obj_set_flex_grow(s_connect_btn, 0);

    s_connect_label = lv_label_create(s_connect_btn);
    lv_label_set_text(s_connect_label, "Connect");
    lv_obj_set_style_text_color(s_connect_label, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(s_connect_label, &lv_font_montserrat_16, 0);
    lv_obj_center(s_connect_label);
    lv_obj_add_event_cb(s_connect_btn, connect_btn_event_cb, LV_EVENT_CLICKED, NULL);

    return screen;
}
