#include "ui_music.h"

#include "esp_log.h"
#include "esp_heap_caps.h"
#include "audio_player.h"
#include "radio_svc.h"
#include "board_hw.h"
#include <math.h>

static const char *TAG = "ui_music";

extern board_hw_ctx_t g_board;

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA

static lv_obj_t *g_play_btn = NULL;
static lv_obj_t *g_play_label = NULL;
static lv_obj_t *g_progress = NULL;
static lv_obj_t *g_track_label = NULL;
static lv_obj_t *g_status_label = NULL;
static lv_timer_t *g_progress_timer = NULL;
static bool g_playing = false;
static int g_progress_val = 0;

static const char *g_demo_tracks[] = {
    "PetPal Demo - Happy",
    "PetPal Demo - Calm",
    "PetPal Demo - Playful",
};
static int g_current_track = 0;

static void generate_tone(float freq, int duration_ms, int sample_rate)
{
    if (!g_board.audio_handle) return;

    int samples = sample_rate * duration_ms / 1000;
    int16_t *buf = heap_caps_malloc(samples * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) return;

    for (int i = 0; i < samples; i++) {
        float t = (float)i / (float)sample_rate;
        float val = sinf(2.0f * 3.14159f * freq * t);
        float env = 1.0f - ((float)i / (float)samples);
        buf[i] = (int16_t)(val * env * 14000);
    }

    audio_player_play((uint8_t *)buf, samples * sizeof(int16_t));
    heap_caps_free(buf);
}

static void play_demo_melody(void)
{
    /* Play a short pleasant melody */
    float notes[] = {523.25f, 587.33f, 659.25f, 698.46f, 783.99f, 698.46f, 659.25f, 587.33f};
    for (int i = 0; i < 8; i++) {
        if (!g_playing) break;
        generate_tone(notes[i], 150, 44100);
    }
}

static void progress_timer_cb(lv_timer_t *timer)
{
    if (!g_playing || !g_progress) return;
    g_progress_val += 2;
    if (g_progress_val > 100) g_progress_val = 0;
    lv_bar_set_value(g_progress, g_progress_val, LV_ANIM_OFF);
}

static void play_btn_cb(lv_event_t *e)
{
    (void)e;
    g_playing = !g_playing;

    if (g_playing) {
        lv_label_set_text(g_play_label, "Pause");
        lv_label_set_text(g_status_label, "Playing");
        if (g_track_label) {
            lv_label_set_text_fmt(g_track_label, "%s", g_demo_tracks[g_current_track]);
        }
        ESP_LOGI(TAG, "Playing demo track: %s", g_demo_tracks[g_current_track]);
        /* Play in a task so LVGL isn't blocked */
        play_demo_melody();
    } else {
        lv_label_set_text(g_play_label, "Play");
        lv_label_set_text(g_status_label, "Paused");
        audio_player_stop();
        ESP_LOGI(TAG, "Paused");
    }
}

static void next_btn_cb(lv_event_t *e)
{
    (void)e;
    g_current_track = (g_current_track + 1) % 3;
    if (g_track_label) {
        lv_label_set_text_fmt(g_track_label, "%s", g_demo_tracks[g_current_track]);
    }
    g_progress_val = 0;
    ESP_LOGI(TAG, "Next track: %s", g_demo_tracks[g_current_track]);
}

lv_obj_t *ui_music_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_music_create");

    lv_obj_t *screen = lv_obj_create(parent);
    lv_obj_set_size(screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(screen, 0, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    /* Title */
    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "Music Player");
    lv_obj_set_style_text_color(title, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -120);

    /* Track info */
    g_track_label = lv_label_create(screen);
    lv_label_set_text(g_track_label, g_demo_tracks[0]);
    lv_obj_set_style_text_color(g_track_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(g_track_label, &lv_font_montserrat_16, 0);
    lv_obj_align(g_track_label, LV_ALIGN_CENTER, 0, -70);
    lv_label_set_long_mode(g_track_label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(g_track_label, SCREEN_W - 60);

    /* Status label */
    g_status_label = lv_label_create(screen);
    lv_label_set_text(g_status_label, "Ready");
    lv_obj_set_style_text_color(g_status_label, lv_color_make(0x88, 0x88, 0x88), 0);
    lv_obj_set_style_text_font(g_status_label, &lv_font_montserrat_14, 0);
    lv_obj_align(g_status_label, LV_ALIGN_CENTER, 0, -45);

    /* Progress bar */
    g_progress = lv_bar_create(screen);
    lv_obj_set_width(g_progress, SCREEN_W - 60);
    lv_obj_set_height(g_progress, 8);
    lv_obj_align(g_progress, LV_ALIGN_CENTER, 0, -10);
    lv_bar_set_range(g_progress, 0, 100);
    lv_bar_set_value(g_progress, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_progress, lv_color_make(0x33, 0x33, 0x33), 0);
    lv_obj_set_style_bg_opa(g_progress, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(g_progress, lv_color_make(COLOR_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(g_progress, LV_OPA_COVER, LV_PART_INDICATOR);

    /* Play/Pause button */
    g_play_btn = lv_button_create(screen);
    lv_obj_set_width(g_play_btn, 120);
    lv_obj_set_height(g_play_btn, 44);
    lv_obj_align(g_play_btn, LV_ALIGN_CENTER, 0, 40);
    lv_obj_set_style_bg_color(g_play_btn, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(g_play_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(g_play_btn, 22, 0);
    lv_obj_set_style_border_width(g_play_btn, 0, 0);

    g_play_label = lv_label_create(g_play_btn);
    lv_label_set_text(g_play_label, "Play");
    lv_obj_set_style_text_color(g_play_label, lv_color_black(), 0);
    lv_obj_set_style_text_font(g_play_label, &lv_font_montserrat_16, 0);
    lv_obj_center(g_play_label);
    lv_obj_add_event_cb(g_play_btn, play_btn_cb, LV_EVENT_CLICKED, NULL);

    /* Next track button */
    lv_obj_t *next_btn = lv_button_create(screen);
    lv_obj_set_width(next_btn, 80);
    lv_obj_set_height(next_btn, 36);
    lv_obj_align(next_btn, LV_ALIGN_CENTER, 0, 100);
    lv_obj_set_style_bg_color(next_btn, lv_color_make(0x33, 0x33, 0x33), 0);
    lv_obj_set_style_bg_opa(next_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(next_btn, 18, 0);
    lv_obj_set_style_border_width(next_btn, 0, 0);

    lv_obj_t *next_label = lv_label_create(next_btn);
    lv_label_set_text(next_label, "Next");
    lv_obj_set_style_text_color(next_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(next_label, &lv_font_montserrat_14, 0);
    lv_obj_center(next_label);
    lv_obj_add_event_cb(next_btn, next_btn_cb, LV_EVENT_CLICKED, NULL);

    /* Progress timer */
    g_progress_timer = lv_timer_create(progress_timer_cb, 500, NULL);

    return screen;
}
