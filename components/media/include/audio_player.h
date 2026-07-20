#pragma once

#include "esp_err.h"
#include <stdbool.h>

typedef void (*audio_player_cb_t)(void *ctx);

esp_err_t audio_player_init(void);
esp_err_t audio_player_play(const uint8_t *data, size_t len);
esp_err_t audio_player_stop(void);
esp_err_t audio_player_set_volume(uint8_t volume);
uint8_t audio_player_get_volume(void);
bool audio_player_is_playing(void);
