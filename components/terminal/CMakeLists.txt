idf_component_register(
    SRCS
        "terminal.c"
        "escape_parser.c"
    INCLUDE_DIRS "include"
    REQUIRES lvgl__lvgl esp_psram esp_timer
)
