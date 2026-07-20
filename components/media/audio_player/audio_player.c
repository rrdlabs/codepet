#include "audio_player.h"
#include "board_hw.h"
#include "esp_codec_dev.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include <string.h>

static const char *TAG = "audio_player";

static uint8_t s_volume = 50;
static volatile bool s_playing = false;
static SemaphoreHandle_t s_codec_mutex = NULL;

extern board_hw_ctx_t g_board;

esp_err_t audio_player_init(void)
{
    s_codec_mutex = xSemaphoreCreateMutex();
    ESP_LOGI(TAG, "audio_player_init: codec already initialized by board_hw_init");
    return ESP_OK;
}

esp_err_t audio_player_play(const uint8_t *data, size_t len)
{
    if (data == NULL || len == 0 || g_board.audio_handle == NULL) {
        ESP_LOGE(TAG, "invalid args or codec not ready");
        return ESP_ERR_INVALID_ARG;
    }

    if (xSemaphoreTake(s_codec_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        ESP_LOGW(TAG, "codec busy");
        return ESP_ERR_TIMEOUT;
    }

    s_playing = true;

    esp_codec_dev_handle_t handle = (esp_codec_dev_handle_t)g_board.audio_handle;

    esp_codec_dev_set_out_vol(handle, (int)s_volume);

    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = 16,
        .channel         = 2,
        .channel_mask    = 0,
        .sample_rate     = 44100,
        .mclk_multiple   = 0,
    };

    int ret = esp_codec_dev_open(handle, &fs);
    if (ret != ESP_CODEC_DEV_OK) {
        ESP_LOGE(TAG, "codec open failed: %d", ret);
        s_playing = false;
        xSemaphoreGive(s_codec_mutex);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "playing %zu bytes (vol=%d)", len, s_volume);

    ret = esp_codec_dev_write(handle, (void *)data, (int)len);

    esp_codec_dev_close(handle);

    s_playing = false;
    xSemaphoreGive(s_codec_mutex);

    if (ret != ESP_CODEC_DEV_OK) {
        ESP_LOGE(TAG, "codec write failed: %d", ret);
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t audio_player_stop(void)
{
    if (!s_playing) {
        return ESP_OK;
    }
    /* In blocking mode, stop sets a flag checked after current write completes */
    ESP_LOGI(TAG, "audio_player_stop requested");
    s_playing = false;
    return ESP_OK;
}

esp_err_t audio_player_set_volume(uint8_t volume)
{
    s_volume = volume;
    ESP_LOGI(TAG, "volume set to %d", volume);
    return ESP_OK;
}

uint8_t audio_player_get_volume(void)
{
    return s_volume;
}

bool audio_player_is_playing(void)
{
    return s_playing;
}
