#pragma once

#include "esp_err.h"

typedef enum {
    WIFI_PROV_STATE_IDLE = 0,
    WIFI_PROV_STATE_AP_ACTIVE,
    WIFI_PROV_STATE_CONNECTING,
    WIFI_PROV_STATE_CONNECTED,
    WIFI_PROV_STATE_FAILED,
} wifi_prov_state_t;

typedef void (*wifi_prov_cb_t)(wifi_prov_state_t state);

esp_err_t wifi_prov_init(void);
esp_err_t wifi_prov_start(void);
wifi_prov_state_t wifi_prov_get_state(void);
void wifi_prov_set_callback(wifi_prov_cb_t cb);
esp_err_t wifi_prov_get_ssid(char *buf, size_t len);
