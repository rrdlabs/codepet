idf_component_register(
    SRCS "board_hw.c"
    INCLUDE_DIRS "include"
    REQUIRES waveshare__esp32_s3_touch_amoled_1_8 maucke__esp_lcd_sh8601 espressif__esp_lcd_touch_ft5x06 esp_lcd esp_driver_i2c esp_driver_i2s esp_driver_gpio esp_driver_spi esp_psram
    PRIV_REQUIRES esp_io_expander_tca9554 lvgl__lvgl esp_lvgl_port fatfs sdmmc
)
