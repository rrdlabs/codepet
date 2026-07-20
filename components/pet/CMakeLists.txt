idf_component_register(
    SRCS "pet_state.c" "pet_anim.c" "pet_ai.c" "pet_input.c"
    INCLUDE_DIRS "include" "."
    REQUIRES lvgl__lvgl esp_lcd esp_timer esp_psram
)
