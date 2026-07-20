#include "terminal.h"
#include "escape_parser.h"
#include "esp_log.h"
#include "lvgl.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "terminal";

typedef struct {
    uint16_t ch;
    uint8_t fg;
    uint8_t bg;
    uint8_t bold;
    uint8_t underline;
    uint8_t inverse;
} term_cell_t;

static term_cell_t s_grid[TERM_ROWS][TERM_COLS];
static term_cell_t s_scrollback[TERM_SCROLLBACK][TERM_COLS];
static int s_scroll_count = 0;
static int s_cursor_x = 0;
static int s_cursor_y = 0;
static int s_saved_x = 0;
static int s_saved_y = 0;
static int s_scroll_top = 0;
static int s_scroll_bottom = TERM_ROWS - 1;
static uint8_t s_fg = 7;
static uint8_t s_bg = 0;
static uint8_t s_bold = 0;
static uint8_t s_underline = 0;
static uint8_t s_inverse = 0;
static bool s_autowrap = true;
static bool s_origin_mode = false;

static lv_obj_t *s_container = NULL;
static lv_obj_t *s_row_labels[TERM_ROWS] = {0};
static terminal_key_cb_t s_key_cb = NULL;

static void update_row_label(int row)
{
    if (!s_row_labels[row] || row < 0 || row >= TERM_ROWS) return;

    char text[TERM_COLS + 1];
    for (int c = 0; c < TERM_COLS; c++) {
        text[c] = (char)(s_grid[row][c].ch & 0xFF);
        if (text[c] == 0) text[c] = ' ';
    }
    text[TERM_COLS] = '\0';

    /* Strip trailing spaces */
    int last = TERM_COLS - 1;
    while (last >= 0 && text[last] == ' ') last--;
    text[last + 1] = '\0';

    lv_label_set_text(s_row_labels[row], text);

    /* Use white text for simplicity (per-char coloring would need rich text) */
    lv_obj_set_style_text_color(s_row_labels[row], lv_color_white(), 0);
}

static void scroll_up(void)
{
    /* Save top row to scrollback */
    if (s_scroll_count < TERM_SCROLLBACK) {
        memcpy(s_scrollback[s_scroll_count], s_grid[0], sizeof(s_grid[0]));
        s_scroll_count++;
    } else {
        /* Shift scrollback */
        memmove(s_scrollback, s_scrollback[1],
                (TERM_SCROLLBACK - 1) * sizeof(s_scrollback[0]));
        memcpy(s_scrollback[TERM_SCROLLBACK - 1], s_grid[0], sizeof(s_grid[0]));
    }

    /* Shift grid up */
    memmove(s_grid, s_grid[1], (TERM_ROWS - 1) * sizeof(s_grid[0]));

    /* Clear bottom row */
    for (int c = 0; c < TERM_COLS; c++) {
        s_grid[TERM_ROWS - 1][c].ch = ' ';
        s_grid[TERM_ROWS - 1][c].fg = s_fg;
        s_grid[TERM_ROWS - 1][c].bg = s_bg;
        s_grid[TERM_ROWS - 1][c].bold = s_bold;
        s_grid[TERM_ROWS - 1][c].underline = s_underline;
        s_grid[TERM_ROWS - 1][c].inverse = s_inverse;
    }
}

static void scroll_down(void)
{
    memmove(s_grid[1], s_grid, (TERM_ROWS - 1) * sizeof(s_grid[0]));
    for (int c = 0; c < TERM_COLS; c++) {
        s_grid[0][c].ch = ' ';
        s_grid[0][c].fg = s_fg;
        s_grid[0][c].bg = s_bg;
    }
}

static void newline(void)
{
    s_cursor_y++;
    if (s_cursor_y > s_scroll_bottom) {
        s_cursor_y = s_scroll_bottom;
        scroll_up();
    }
}

static void carriage_return(void)
{
    s_cursor_x = 0;
}

static void insert_char(char c)
{
    if (s_cursor_x >= TERM_COLS) {
        if (s_autowrap) {
            carriage_return();
            newline();
        } else {
            s_cursor_x = TERM_COLS - 1;
        }
    }

    term_cell_t *cell = &s_grid[s_cursor_y][s_cursor_x];
    cell->ch = (uint8_t)c;
    cell->fg = s_fg;
    cell->bg = s_bg;
    cell->bold = s_bold;
    cell->underline = s_underline;
    cell->inverse = s_inverse;

    s_cursor_x++;
}

static void clear_screen(void)
{
    for (int r = 0; r < TERM_ROWS; r++) {
        for (int c = 0; c < TERM_COLS; c++) {
            s_grid[r][c].ch = ' ';
            s_grid[r][c].fg = s_fg;
            s_grid[r][c].bg = s_bg;
            s_grid[r][c].bold = 0;
            s_grid[r][c].underline = 0;
            s_grid[r][c].inverse = 0;
        }
    }
    s_cursor_x = 0;
    s_cursor_y = 0;
}

static void clear_line(int line)
{
    int row = (line < 0) ? s_cursor_y : line;
    for (int c = 0; c < TERM_COLS; c++) {
        s_grid[row][c].ch = ' ';
        s_grid[row][c].fg = s_fg;
        s_grid[row][c].bg = s_bg;
    }
}

static void set_sgr(int param)
{
    switch (param) {
    case 0: s_fg = 7; s_bg = 0; s_bold = 0; s_underline = 0; s_inverse = 0; break;
    case 1: s_bold = 1; break;
    case 4: s_underline = 1; break;
    case 7: s_inverse = 1; break;
    case 22: s_bold = 0; break;
    case 24: s_underline = 0; break;
    case 27: s_inverse = 0; break;
    case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37:
        s_fg = param - 30; break;
    case 39: s_fg = 7; break;
    case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47:
        s_bg = param - 40; break;
    case 49: s_bg = 0; break;
    }
}

esp_err_t terminal_init(lv_obj_t *parent)
{
    if (!parent) return ESP_ERR_INVALID_ARG;

    s_container = parent;

    clear_screen();
    escape_init();

    /* Create row labels */
    int row_h = 16;
    for (int r = 0; r < TERM_ROWS; r++) {
        s_row_labels[r] = lv_label_create(s_container);
        lv_obj_set_style_text_font(s_row_labels[r], &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(s_row_labels[r], lv_color_white(), 0);
        lv_obj_set_style_bg_color(s_row_labels[r], lv_color_black(), 0);
        lv_label_set_text(s_row_labels[r], "");
        lv_obj_align(s_row_labels[r], LV_ALIGN_TOP_LEFT, 2, r * row_h);
        update_row_label(r);
    }

    ESP_LOGI(TAG, "Terminal initialized: %dx%d", TERM_COLS, TERM_ROWS);
    return ESP_OK;
}

esp_err_t terminal_write(const char *data, size_t len)
{
    if (!data || len == 0) return ESP_OK;

    for (size_t i = 0; i < len; i++) {
        terminal_process_char(data[i]);
    }

    /* Update all touched rows */
    for (int r = 0; r < TERM_ROWS; r++) {
        update_row_label(r);
    }

    return ESP_OK;
}

esp_err_t terminal_write_str(const char *str)
{
    if (!str) return ESP_OK;
    return terminal_write(str, strlen(str));
}

void terminal_clear(void)
{
    clear_screen();
    for (int r = 0; r < TERM_ROWS; r++) {
        update_row_label(r);
    }
}

void terminal_scroll(int lines)
{
    if (lines > 0) {
        for (int i = 0; i < lines; i++) scroll_up();
    } else if (lines < 0) {
        for (int i = 0; i < -lines; i++) scroll_down();
    }
    for (int r = 0; r < TERM_ROWS; r++) {
        update_row_label(r);
    }
}

lv_obj_t *terminal_get_obj(void)
{
    return s_container;
}

void terminal_set_key_callback(terminal_key_cb_t cb)
{
    s_key_cb = cb;
}

void terminal_process_char(char c)
{
    if (c == '\x1b') {
        escape_reset();
        return;
    }

    int esc_state = escape_feed(c);

    if (esc_state == 1) {
        /* Complete escape sequence */
        int params[16];
        int param_count = 0;
        escape_get_params(params, &param_count);

        if (escape_is_csi()) {
            char final = escape_get_final();
            switch (final) {
            case 'm': /* SGR */
                for (int i = 0; i < param_count; i++) {
                    set_sgr(params[i]);
                }
                if (param_count == 0) set_sgr(0);
                break;
            case 'H': /* Cursor position */
            case 'f': {
                int row = (param_count >= 1 && params[0] > 0) ? params[0] - 1 : 0;
                int col = (param_count >= 2 && params[1] > 0) ? params[1] - 1 : 0;
                s_cursor_y = (row < TERM_ROWS) ? row : TERM_ROWS - 1;
                s_cursor_x = (col < TERM_COLS) ? col : TERM_COLS - 1;
                break;
            }
            case 'J': /* Erase in display */
                if (param_count == 0 || params[0] == 0) {
                    /* Clear from cursor to end */
                    for (int c = s_cursor_x; c < TERM_COLS; c++) {
                        s_grid[s_cursor_y][c].ch = ' ';
                    }
                    for (int r = s_cursor_y + 1; r < TERM_ROWS; r++) {
                        clear_line(r);
                    }
                } else if (params[0] == 2) {
                    clear_screen();
                }
                break;
            case 'K': /* Erase in line */
                if (param_count == 0 || params[0] == 0) {
                    for (int c = s_cursor_x; c < TERM_COLS; c++) {
                        s_grid[s_cursor_y][c].ch = ' ';
                    }
                } else if (params[0] == 2) {
                    clear_line(s_cursor_y);
                }
                break;
            case 'A': { /* Cursor up */
                int n = (param_count >= 1) ? params[0] : 1;
                s_cursor_y -= n;
                if (s_cursor_y < 0) s_cursor_y = 0;
                break;
            }
            case 'B': { /* Cursor down */
                int n = (param_count >= 1) ? params[0] : 1;
                s_cursor_y += n;
                if (s_cursor_y >= TERM_ROWS) s_cursor_y = TERM_ROWS - 1;
                break;
            }
            case 'C': { /* Cursor forward */
                int n = (param_count >= 1) ? params[0] : 1;
                s_cursor_x += n;
                if (s_cursor_x >= TERM_COLS) s_cursor_x = TERM_COLS - 1;
                break;
            }
            case 'D': { /* Cursor back */
                int n = (param_count >= 1) ? params[0] : 1;
                s_cursor_x -= n;
                if (s_cursor_x < 0) s_cursor_x = 0;
                break;
            }
            case 'S': { /* Scroll up */
                int n = (param_count >= 1) ? params[0] : 1;
                for (int i = 0; i < n; i++) scroll_up();
                break;
            }
            case 'T': { /* Scroll down */
                int n = (param_count >= 1) ? params[0] : 1;
                for (int i = 0; i < n; i++) scroll_down();
                break;
            }
            case 'r': { /* Set scrolling region */
                int top = (param_count >= 1) ? params[0] - 1 : 0;
                int bot = (param_count >= 2) ? params[1] - 1 : TERM_ROWS - 1;
                s_scroll_top = (top >= 0 && top < TERM_ROWS) ? top : 0;
                s_scroll_bottom = (bot > s_scroll_top && bot < TERM_ROWS) ? bot : TERM_ROWS - 1;
                s_cursor_x = 0;
                s_cursor_y = 0;
                break;
            }
            case 'l': /* Reset mode */
                if (param_count >= 1 && params[0] == 25) {
                    /* Hide cursor - ignore for now */
                }
                break;
            case 'h': /* Set mode */
                if (param_count >= 1 && params[0] == 25) {
                    /* Show cursor - ignore for now */
                }
                break;
            case 'n': /* Device status report */
                if (param_count >= 1 && params[0] == 6) {
                    /* Cursor position report - can't send back easily */
                }
                break;
            default:
                ESP_LOGD(TAG, "Unhandled CSI: ESC[%d...%c", param_count > 0 ? params[0] : 0, final);
                break;
            }
        } else {
            /* Non-CSI escape sequences */
            char final = escape_get_final();
            switch (final) {
            case '7': /* Save cursor */
                s_saved_x = s_cursor_x;
                s_saved_y = s_cursor_y;
                break;
            case '8': /* Restore cursor */
                s_cursor_x = s_saved_x;
                s_cursor_y = s_saved_y;
                break;
            case 'D': /* Index (move down, scroll if at bottom) */
                newline();
                break;
            case 'E': /* Next line */
                carriage_return();
                newline();
                break;
            case 'M': /* Reverse index (move up, scroll if at top) */
                s_cursor_y--;
                if (s_cursor_y < s_scroll_top) {
                    s_cursor_y = s_scroll_top;
                    scroll_down();
                }
                break;
            default:
                ESP_LOGD(TAG, "Unhandled ESC %c", final);
                break;
            }
        }
        return;
    }

    if (esc_state == -1) {
        /* Invalid sequence, just ignore */
        return;
    }

    /* Normal character processing */
    switch (c) {
    case '\n':
    case '\x0B': /* VT */
    case '\x0C': /* FF */
        newline();
        break;
    case '\r':
        carriage_return();
        break;
    case '\t':
        s_cursor_x = (s_cursor_x + 8) & ~7;
        if (s_cursor_x >= TERM_COLS) s_cursor_x = TERM_COLS - 1;
        break;
    case '\b':
        if (s_cursor_x > 0) s_cursor_x--;
        break;
    case '\a': /* BEL */
        break;
    default:
        if (c >= 0x20 && c < 0x7F) {
            insert_char(c);
        }
        break;
    }
}
