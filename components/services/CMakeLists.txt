idf_component_register(
    SRCS
        "wifi_prov/wifi_prov.c"
        "email_svc/email_svc.c"
        "calendar_svc/calendar_svc.c"
        "github_svc/github_svc.c"
        "ai_svc/ai_svc.c"
        "spotify_svc/spotify_svc.c"
        "radio_svc/radio_svc.c"
        "ntp_svc/ntp_svc.c"
        "notify_svc/notify_svc.c"
        "shell_svc/shell_svc.c"
    INCLUDE_DIRS "include" "../terminal/include"
    REQUIRES
        esp_wifi esp_netif esp_event esp_http_client esp_http_server
        esp_https_ota nvs_flash lwip json board_hw esp_psram esp_timer mdns
        mbedtls esp_ringbuf driver terminal
)
