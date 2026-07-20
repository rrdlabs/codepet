#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_sntp.h"
#include "ntp_svc.h"

static const char *TAG = "ntp_svc";

static bool s_initialized = false;

esp_err_t ntp_svc_init(void)
{
    if (s_initialized) {
        return ESP_OK;
    }

    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_init();

    s_initialized = true;
    ESP_LOGI(TAG, "NTP service initialized");
    return ESP_OK;
}

esp_err_t ntp_svc_sync(void)
{
    if (!s_initialized) {
        ntp_svc_init();
    }

    for (int i = 0; i < 50; i++) {
        if (ntp_svc_is_synced()) {
            ESP_LOGI(TAG, "NTP synchronized");
            return ESP_OK;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    ESP_LOGW(TAG, "NTP sync timeout");
    return ESP_ERR_TIMEOUT;
}

bool ntp_svc_is_synced(void)
{
    return sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
}
