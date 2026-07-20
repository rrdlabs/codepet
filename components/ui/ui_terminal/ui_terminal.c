#include "ui_terminal.h"
#include "terminal.h"
#include "osk.h"
#include "shell.h"
#include "esp_log.h"
#include "bsp/esp32_s3_touch_amoled_1_8.h"

#include <string.h>

static const char *TAG = "ui_terminal";

#define SCREEN_W 368
#define SCREEN_H 448
#define COLOR_ACCENT 0x00, 0xFF, 0xAA

static lv_obj_t *s_screen = NULL;
static char s_input_buf[256] = {0};
static int s_input_len = 0;

static void terminal_output_cb(const char *data, size_t len)
{
    if (!s_screen) return;
    bsp_display_lock(0);
    terminal_write(data, len);
    bsp_display_unlock();
}

static void osk_key_cb(const char *text, size_t len)
{
    if (!text || len == 0) return;

    /* Append to input buffer */
    if (s_input_len + (int)len < (int)sizeof(s_input_buf) - 1) {
        memcpy(s_input_buf + s_input_len, text, len);
        s_input_len += len;
        s_input_buf[s_input_len] = '\0';
    }

    /* Send to terminal for echo */
    terminal_write(text, len);

    /* Send to shell */
    shell_write_input(text, len);
}

static void osk_special_cb(const char *action)
{
    if (!action) return;

    if (strcmp(action, "enter") == 0) {
        /* Send newline to shell */
        const char *nl = "\r\n";
        terminal_write(nl, 2);
        shell_write_input("\r\n", 2);
        s_input_len = 0;
        s_input_buf[0] = '\0';
    } else if (strcmp(action, "backspace") == 0) {
        if (s_input_len > 0) {
            s_input_len--;
            s_input_buf[s_input_len] = '\0';
            /* Erase char on terminal */
            terminal_write("\b \b", 3);
            shell_write_input("\b", 1);
        }
    } else if (strcmp(action, "tab") == 0) {
        terminal_write("    ", 4);
        shell_write_input("\t", 1);
    } else if (strcmp(action, "escape") == 0) {
        shell_write_input("\x1b", 1);
    } else if (strcmp(action, "ctrl+c") == 0) {
        terminal_write("^C\r\n", 4);
        shell_write_input("\x03", 1);
        s_input_len = 0;
        s_input_buf[0] = '\0';
    } else if (strcmp(action, "left") == 0) {
        shell_write_input("\x1b[D", 3);
    } else if (strcmp(action, "right") == 0) {
        shell_write_input("\x1b[C", 3);
    }
}

lv_obj_t *ui_terminal_create(lv_obj_t *parent)
{
    ESP_LOGI(TAG, "Creating terminal screen");

    s_screen = lv_obj_create(parent);
    lv_obj_set_size(s_screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(s_screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_screen, 0, 0);
    lv_obj_set_style_pad_all(s_screen, 0, 0);
    lv_obj_clear_flag(s_screen, LV_OBJ_FLAG_SCROLLABLE);

    /* Status bar at top */
    lv_obj_t *status_bar = lv_obj_create(s_screen);
    lv_obj_set_size(status_bar, SCREEN_W, 24);
    lv_obj_align(status_bar, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(status_bar, lv_color_make(0x11, 0x11, 0x11), 0);
    lv_obj_set_style_bg_opa(status_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(status_bar, 0, 0);
    lv_obj_set_style_pad_all(status_bar, 2, 0);

    lv_obj_t *status_label = lv_label_create(status_bar);
    lv_label_set_text(status_label, "Terminal - Local Shell");
    lv_obj_set_style_text_color(status_label, lv_color_make(COLOR_ACCENT), 0);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14, 0);
    lv_obj_center(status_label);

    /* Terminal area (above OSK) */
    lv_obj_t *term_container = lv_obj_create(s_screen);
    lv_obj_set_size(term_container, SCREEN_W, SCREEN_H - 24);
    lv_obj_align(term_container, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_set_style_bg_opa(term_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(term_container, 0, 0);
    lv_obj_set_style_pad_all(term_container, 2, 0);
    lv_obj_clear_flag(term_container, LV_OBJ_FLAG_SCROLLABLE);

    /* Initialize terminal */
    terminal_init(term_container);
    terminal_set_key_callback(NULL);

    /* Initialize OSK at the bottom */
    lv_obj_t *term_obj = terminal_get_obj();
    if (term_obj) {
        /* OSK goes below terminal */
        osk_init(s_screen);
        osk_set_key_callback(osk_key_cb);
        osk_set_special_callback(osk_special_cb);
        osk_show();
    }

    /* Connect shell output to terminal */
    shell_set_output_callback(terminal_output_cb);

    /* Show welcome message */
    terminal_write_str("PetPal Terminal v1.0\r\n");
    terminal_write_str("Type 'help' for builtins or 'connect <host> <port>' for remote.\r\n");
    terminal_write_str("Press Esc for shell commands.\r\n\r\n");

    ESP_LOGI(TAG, "Terminal screen created");
    return s_screen;
}
