#pragma once

#include "esp_err.h"
#include <stdint.h>

typedef void (*stream_reader_cb_t)(const uint8_t *data, size_t len, void *ctx);

esp_err_t stream_reader_init(void);
esp_err_t stream_reader_start(const char *url, stream_reader_cb_t cb, void *ctx);
esp_err_t stream_reader_stop(void);
