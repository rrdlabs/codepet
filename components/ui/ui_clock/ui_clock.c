#include "ui_clock.h"

#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"

#include <time.h>
#include <stdio.h>

static const char *TAG = "ui_clock";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA
#define COLOR_DIM    0xAA, 0xAA, 0xAA

static lv_obj_t *g_clock_screen;
static lv_obj_t *g_time_label;
static lv_obj_t *g_date_label;
static lv_obj_t *g_dow_label;

static const char *DOW_NAMES[] = {
    "Sunday", "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday"
};

lv_obj_t *ui_clock_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "ui_clock_create");

    g_clock_screen = lv_obj_create(parent);
    lv_obj_set_size(g_clock_screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_clock_screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_clock_screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(g_clock_screen, 0, 0);
    lv_obj_set_style_pad_all(g_clock_screen, 0, 0);
    lv_obj_clear_flag(g_clock_screen, LV_OBJ_FLAG_SCROLLABLE);

    /* Time HH:MM:SS — large */
    g_time_label = lv_label_create(g_clock_screen);
    lv_label_set_text(g_time_label, "00:00:00");
    lv_obj_set_style_text_color(g_time_label, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(g_time_label, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_align(g_time_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_time_label, LV_ALIGN_CENTER, 0, -60);

    /* Date YYYY-MM-DD */
    g_date_label = lv_label_create(g_clock_screen);
    lv_label_set_text(g_date_label, "2000-01-01");
    lv_obj_set_style_text_color(g_date_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(g_date_label, &lv_font_montserrat_20, 0);
    lv_obj_align(g_date_label, LV_ALIGN_CENTER, 0, 0);

    /* Day of week */
    g_dow_label = lv_label_create(g_clock_screen);
    lv_label_set_text(g_dow_label, "Monday");
    lv_obj_set_style_text_color(g_dow_label, lv_color_make(COLOR_DIM), 0);
    lv_obj_set_style_text_font(g_dow_label, &lv_font_montserrat_16, 0);
    lv_obj_align(g_dow_label, LV_ALIGN_CENTER, 0, 40);

    return g_clock_screen;
}

void ui_clock_update(void)
{
    if (!g_clock_screen) {
        return;
    }

    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);

    char time_buf[12];
    snprintf(time_buf, sizeof(time_buf), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    lv_label_set_text(g_time_label, time_buf);

    lv_label_set_text_fmt(g_date_label, "%04d-%02d-%02d",
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);

    if (t.tm_wday >= 0 && t.tm_wday <= 6) {
        lv_label_set_text(g_dow_label, DOW_NAMES[t.tm_wday]);
    }
}
