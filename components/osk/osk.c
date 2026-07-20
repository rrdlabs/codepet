#include "osk.h"
#include "esp_log.h"
#include "lvgl.h"
#include <string.h>

static const char *TAG = "osk";

#define OSK_KEY_H      28
#define OSK_KEY_PAD    2
#define OSK_ROW_H      (OSK_KEY_H + OSK_KEY_PAD)
#define OSK_NUM_ROWS   6
#define OSK_TOTAL_H    (OSK_ROW_H * OSK_NUM_ROWS + 24)

static lv_obj_t *s_container = NULL;
static osk_key_cb_t s_key_cb = NULL;
static osk_special_cb_t s_special_cb = NULL;
static bool s_shifted = false;
static lv_obj_t *s_shift_btn = NULL;
static lv_obj_t *s_shift_label = NULL;

typedef struct {
    const char *label;
    const char *output;
    bool is_special;
    const char *action;
    int width;
} osk_key_t;

static const osk_key_t ROW_NUMBERS[] = {
    {"1","1",false,NULL,0}, {"2","2",false,NULL,0}, {"3","3",false,NULL,0},
    {"4","4",false,NULL,0}, {"5","5",false,NULL,0}, {"6","6",false,NULL,0},
    {"7","7",false,NULL,0}, {"8","8",false,NULL,0}, {"9","9",false,NULL,0},
    {"0","0",false,NULL,0}, {"-","-",false,NULL,0}, {"=", "=",false,NULL,0},
};
#define ROW_NUM_COUNT 12

static const osk_key_t ROW_QWERTY[] = {
    {"q","q",false,NULL,0}, {"w","w",false,NULL,0}, {"e","e",false,NULL,0},
    {"r","r",false,NULL,0}, {"t","t",false,NULL,0}, {"y","y",false,NULL,0},
    {"u","u",false,NULL,0}, {"i","i",false,NULL,0}, {"o","o",false,NULL,0},
    {"p","p",false,NULL,0}, {"[","[",false,NULL,0}, {"]","]",false,NULL,0},
    {"\\","\\",false,NULL,0},
};
#define ROW_QWERTY_COUNT 13

static const osk_key_t ROW_HOME[] = {
    {"a","a",false,NULL,0}, {"s","s",false,NULL,0}, {"d","d",false,NULL,0},
    {"f","f",false,NULL,0}, {"g","g",false,NULL,0}, {"h","h",false,NULL,0},
    {"j","j",false,NULL,0}, {"k","k",false,NULL,0}, {"l","l",false,NULL,0},
    {";",";",false,NULL,0}, {"'","'",false,NULL,0},
};
#define ROW_HOME_COUNT 11

static const osk_key_t ROW_BOTTOM[] = {
    {"z","z",false,NULL,0}, {"x","x",false,NULL,0}, {"c","c",false,NULL,0},
    {"v","v",false,NULL,0}, {"b","b",false,NULL,0}, {"n","n",false,NULL,0},
    {"m","m",false,NULL,0}, {",",",",false,NULL,0}, {".",".",false,NULL,0},
    {"/","/",false,NULL,0},
};
#define ROW_BOTTOM_COUNT 10

static void key_event_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_target(e);
    const osk_key_t *key = (const osk_key_t *)lv_event_get_user_data(e);
    if (!key) return;

    /* Visual feedback - brief highlight */
    lv_obj_set_style_bg_color(btn, lv_color_make(0x00, 0xFF, 0xAA), 0);

    if (key->is_special && key->action) {
        if (s_special_cb) {
            s_special_cb(key->action);
        }
    } else {
        const char *output = key->output;
        char shifted_buf[2] = {0};
        if (s_shifted && output[0] >= 'a' && output[0] <= 'z') {
            shifted_buf[0] = output[0] - 32;
            output = shifted_buf;
        }
        if (s_key_cb && output) {
            s_key_cb(output, strlen(output));
        }
    }

    /* Reset button color after 100ms */
    lv_obj_set_style_bg_color(btn, lv_color_make(0x22, 0x22, 0x22), 0);
}

static lv_obj_t *create_key(lv_obj_t *row, const osk_key_t *key)
{
    lv_obj_t *btn = lv_button_create(row);
    int w = key->width > 0 ? key->width : 26;
    lv_obj_set_size(btn, w, OSK_KEY_H);
    lv_obj_set_style_bg_color(btn, lv_color_make(0x22, 0x22, 0x22), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 4, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, key->label);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
    lv_obj_center(label);

    lv_obj_add_event_cb(btn, key_event_cb, LV_EVENT_CLICKED, (void *)key);
    return btn;
}

static void shift_event_cb(lv_event_t *e)
{
    (void)e;
    s_shifted = !s_shifted;
    if (s_shift_label) {
        lv_label_set_text(s_shift_label, s_shifted ? "SHIFT" : "Shift");
    }
    if (s_shift_btn) {
        lv_obj_set_style_bg_color(s_shift_btn,
            s_shifted ? lv_color_make(0x00, 0xFF, 0xAA) : lv_color_make(0x44, 0x44, 0x44), 0);
    }
}

esp_err_t osk_init(lv_obj_t *parent)
{
    if (!parent) return ESP_ERR_INVALID_ARG;

    /* Create OSK container at the bottom of the parent */
    int parent_h = lv_obj_get_height(parent);
    int osk_top = parent_h - OSK_TOTAL_H;
    if (osk_top < 0) osk_top = 0;

    s_container = lv_obj_create(parent);
    lv_obj_set_size(s_container, 368, OSK_TOTAL_H);
    lv_obj_set_pos(s_container, 0, osk_top);
    lv_obj_set_style_bg_color(s_container, lv_color_make(0x11, 0x11, 0x11), 0);
    lv_obj_set_style_bg_opa(s_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_container, 0, 0);
    lv_obj_set_style_pad_all(s_container, 2, 0);
    lv_obj_clear_flag(s_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(s_container, LV_FLEX_FLOW_COLUMN);

    /* Row 0: Numbers */
    lv_obj_t *row0 = lv_obj_create(s_container);
    lv_obj_set_size(row0, 360, OSK_ROW_H);
    lv_obj_set_style_bg_opa(row0, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row0, 0, 0);
    lv_obj_set_style_pad_all(row0, 1, 0);
    lv_obj_set_flex_flow(row0, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row0, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row0, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < ROW_NUM_COUNT; i++) {
        create_key(row0, &ROW_NUMBERS[i]);
    }

    /* Row 1: QWERTY */
    lv_obj_t *row1 = lv_obj_create(s_container);
    lv_obj_set_size(row1, 360, OSK_ROW_H);
    lv_obj_set_style_bg_opa(row1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row1, 0, 0);
    lv_obj_set_style_pad_all(row1, 1, 0);
    lv_obj_set_flex_flow(row1, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row1, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row1, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < ROW_QWERTY_COUNT; i++) {
        create_key(row1, &ROW_QWERTY[i]);
    }

    /* Row 2: Home row */
    lv_obj_t *row2 = lv_obj_create(s_container);
    lv_obj_set_size(row2, 360, OSK_ROW_H);
    lv_obj_set_style_bg_opa(row2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row2, 0, 0);
    lv_obj_set_style_pad_all(row2, 1, 0);
    lv_obj_set_flex_flow(row2, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row2, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row2, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < ROW_HOME_COUNT; i++) {
        create_key(row2, &ROW_HOME[i]);
    }

    /* Row 3: Bottom row */
    lv_obj_t *row3 = lv_obj_create(s_container);
    lv_obj_set_size(row3, 360, OSK_ROW_H);
    lv_obj_set_style_bg_opa(row3, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row3, 0, 0);
    lv_obj_set_style_pad_all(row3, 1, 0);
    lv_obj_set_flex_flow(row3, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row3, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row3, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < ROW_BOTTOM_COUNT; i++) {
        create_key(row3, &ROW_BOTTOM[i]);
    }

    /* Row 4: Control keys */
    lv_obj_t *row4 = lv_obj_create(s_container);
    lv_obj_set_size(row4, 360, OSK_ROW_H);
    lv_obj_set_style_bg_opa(row4, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row4, 0, 0);
    lv_obj_set_style_pad_all(row4, 1, 0);
    lv_obj_set_flex_flow(row4, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row4, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row4, LV_OBJ_FLAG_SCROLLABLE);

    /* Control keys */
    static const osk_key_t esc_key = {"Esc", NULL, true, "escape", 40};
    static const osk_key_t tab_key = {"Tab", NULL, true, "tab", 36};
    static const osk_key_t bsp_key = {"<=", NULL, true, "backspace", 36};
    static const osk_key_t left_key = {"<", NULL, true, "left", 28};
    static const osk_key_t space_key = {"Space", NULL, false, NULL, 100};
    static const osk_key_t right_key = {">", NULL, true, "right", 28};
    static const osk_key_t ctrl_c_key = {"^C", NULL, true, "ctrl+c", 36};
    static const osk_key_t enter_key = {"Enter", NULL, true, "enter", 48};

    create_key(row4, &esc_key);
    create_key(row4, &tab_key);
    create_key(row4, &bsp_key);

    /* Shift button */
    s_shift_btn = lv_button_create(row4);
    lv_obj_set_size(s_shift_btn, 36, OSK_KEY_H);
    lv_obj_set_style_bg_color(s_shift_btn, lv_color_make(0x44, 0x44, 0x44), 0);
    lv_obj_set_style_bg_opa(s_shift_btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_shift_btn, 4, 0);
    lv_obj_set_style_border_width(s_shift_btn, 0, 0);
    lv_obj_set_style_pad_all(s_shift_btn, 0, 0);
    s_shift_label = lv_label_create(s_shift_btn);
    lv_label_set_text(s_shift_label, "Shift");
    lv_obj_set_style_text_color(s_shift_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(s_shift_label, &lv_font_montserrat_14, 0);
    lv_obj_center(s_shift_label);
    lv_obj_add_event_cb(s_shift_btn, shift_event_cb, LV_EVENT_CLICKED, NULL);

    create_key(row4, &left_key);
    create_key(row4, &space_key);
    create_key(row4, &right_key);
    create_key(row4, &ctrl_c_key);
    create_key(row4, &enter_key);

    ESP_LOGI(TAG, "OSK initialized");
    return ESP_OK;
}

lv_obj_t *osk_get_obj(void)
{
    return s_container;
}

void osk_set_key_callback(osk_key_cb_t cb)
{
    s_key_cb = cb;
}

void osk_set_special_callback(osk_special_cb_t cb)
{
    s_special_cb = cb;
}

void osk_show(void)
{
    if (s_container) {
        lv_obj_clear_flag(s_container, LV_OBJ_FLAG_HIDDEN);
    }
}

void osk_hide(void)
{
    if (s_container) {
        lv_obj_add_flag(s_container, LV_OBJ_FLAG_HIDDEN);
    }
}

bool osk_is_visible(void)
{
    return s_container && !lv_obj_has_flag(s_container, LV_OBJ_FLAG_HIDDEN);
}
