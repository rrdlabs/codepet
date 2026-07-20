#pragma once

#include "esp_err.h"
#include "lvgl.h"

#define TERM_COLS        48
#define TERM_ROWS        20
#define TERM_SCROLLBACK  100
#define TERM_ESC_BUF_LEN 64

typedef void (*terminal_key_cb_t)(const char *text, size_t len);

esp_err_t terminal_init(lv_obj_t *parent);
esp_err_t terminal_write(const char *data, size_t len);
esp_err_t terminal_write_str(const char *str);
void terminal_clear(void);
void terminal_scroll(int lines);
lv_obj_t *terminal_get_obj(void);
void terminal_set_key_callback(terminal_key_cb_t cb);
void terminal_process_char(char c);
