idf_component_register(
    SRCS
        "ui_manager.c"
        "ui_pet/ui_pet.c"
        "ui_clock/ui_clock.c"
        "ui_music/ui_music.c"
        "ui_media/ui_media.c"
        "ui_email/ui_email.c"
        "ui_calendar/ui_calendar.c"
        "ui_ai_chat/ui_ai_chat.c"
        "ui_spotify/ui_spotify.c"
        "ui_github/ui_github.c"
        "ui_settings/ui_settings.c"
        "ui_notify/ui_notify.c"
        "ui_terminal/ui_terminal.c"
    INCLUDE_DIRS "include" "."
    REQUIRES lvgl__lvgl esp_lvgl_port board_hw pet esp_psram esp_timer services media heap terminal osk
)
