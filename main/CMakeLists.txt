idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES board_hw pet ui services media waveshare__esp32_s3_touch_amoled_1_8
             lvgl__lvgl esp_lvgl_port esp_psram esp_timer driver
)
