#include "escape_parser.h"
#include <string.h>

static int s_state = 0;
static char s_params_buf[64];
static int s_params_len = 0;
static int s_params[16];
static int s_param_count = 0;
static int s_current_param = 0;
static bool s_has_param = false;
static char s_final = 0;
static bool s_is_csi = false;

void escape_init(void)
{
    s_state = 0;
    s_params_len = 0;
    s_param_count = 0;
    s_current_param = 0;
    s_has_param = false;
    s_final = 0;
    s_is_csi = false;
}

void escape_reset(void)
{
    s_state = 1;
    s_params_len = 0;
    s_param_count = 0;
    s_current_param = 0;
    s_has_param = false;
    s_final = 0;
    s_is_csi = false;
}

int escape_feed(char c)
{
    switch (s_state) {
    case 0:
        /* Idle - not in escape */
        if (c == '\x1b') {
            escape_reset();
            return 0;
        }
        return -1;

    case 1:
        /* Got ESC, waiting for next char */
        if (c == '[') {
            s_state = 2;
            s_is_csi = true;
            s_params_len = 0;
            return 0;
        } else if (c == ']' || c == '(' || c == ')') {
            s_state = 3; /* Skip intermediate */
            return 0;
        } else {
            /* Single-char ESC sequence like ESC 7, ESC 8, ESC D, ESC M */
            s_final = c;
            s_state = 0;
            s_is_csi = false;
            return 1;
        }

    case 2:
        /* In CSI sequence, collecting params */
        if (c >= '0' && c <= '9') {
            s_current_param = s_current_param * 10 + (c - '0');
            s_has_param = true;
            return 0;
        } else if (c == ';') {
            s_params[s_param_count++] = s_current_param;
            s_current_param = 0;
            if (s_param_count >= 16) s_param_count = 15;
            return 0;
        } else if (c >= 0x40 && c <= 0x7E) {
            /* Final byte */
            if (s_has_param || s_param_count > 0) {
                s_params[s_param_count++] = s_current_param;
            }
            s_final = c;
            s_state = 0;
            return 1;
        } else {
            /* Invalid byte in CSI */
            s_state = 0;
            return -1;
        }

    case 3:
        /* Skip intermediate bytes */
        if (c >= 0x20 && c < 0x40) {
            return 0; /* Skip */
        } else if (c >= 0x40 && c <= 0x7E) {
            s_final = c;
            s_state = 0;
            return 1;
        } else {
            s_state = 0;
            return -1;
        }

    default:
        s_state = 0;
        return -1;
    }
}

void escape_get_params(int *params, int *count)
{
    for (int i = 0; i < s_param_count; i++) {
        params[i] = s_params[i];
    }
    *count = s_param_count;
}

const char *escape_get_string(void)
{
    static char buf[64];
    memcpy(buf, s_params_buf, s_params_len);
    buf[s_params_len] = '\0';
    return buf;
}

char escape_get_final(void)
{
    return s_final;
}

bool escape_is_csi(void)
{
    return s_is_csi;
}
