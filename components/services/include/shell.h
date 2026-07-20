#pragma once

#include "esp_err.h"
#include <stddef.h>

typedef enum {
    SHELL_MODE_LOCAL = 0,
    SHELL_MODE_UART,
    SHELL_MODE_TCP,
} shell_mode_t;

typedef void (*shell_output_cb_t)(const char *data, size_t len);

esp_err_t shell_init(shell_mode_t mode);
esp_err_t shell_start(void);
esp_err_t shell_stop(void);
esp_err_t shell_write_input(const char *data, size_t len);
esp_err_t shell_send_command(const char *cmd);
void shell_set_output_callback(shell_output_cb_t cb);
shell_mode_t shell_get_mode(void);
esp_err_t shell_tcp_connect(const char *host, uint16_t port);
esp_err_t shell_tcp_disconnect(void);
void shell_write_output(const char *data, size_t len);
