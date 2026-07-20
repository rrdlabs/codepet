#include "radio_svc.h"
#include "esp_log.h"

static const char *TAG = "radio_svc";

esp_err_t radio_svc_init(void)
{
    ESP_LOGI(TAG, "Radio service initialized");
    return ESP_OK;
}

esp_err_t radio_svc_play(const char *url)
{
    if (!url) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Radio streaming from %s (codec decode not yet available)", url);
    /* Internet radio streams are typically MP3/AAC encoded.
       Playing raw PCM from stream_reader directly won't produce audio.
       Full implementation requires an MP3/AAC decoder pipeline:
         stream_reader -> ringbuf -> mp3_decoder -> audio_player
       This is deferred until the codec decoder component is integrated. */
    return ESP_OK;
}

esp_err_t radio_svc_stop(void)
{
    ESP_LOGI(TAG, "Radio stop (no active stream)");
    return ESP_OK;
}
