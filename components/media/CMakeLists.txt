idf_component_register(
    SRCS
        "audio_player/audio_player.c"
        "stream_reader/stream_reader.c"
        "img_decoder/img_decoder.c"
    INCLUDE_DIRS "include" "."
    REQUIRES
        waveshare__esp32_s3_touch_amoled_1_8 espressif__esp_jpeg esp_psram fatfs
        esp_http_client esp_ringbuf board_hw espressif__esp_codec_dev
        freertos log lvgl__lvgl heap esp_timer
)
