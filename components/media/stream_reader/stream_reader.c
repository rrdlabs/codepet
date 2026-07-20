#include "stream_reader.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <string.h>

static const char *TAG = "stream_reader";

#define STREAM_BUF_SIZE 4096

static TaskHandle_t          s_task_handle = NULL;
static esp_http_client_handle_t s_client   = NULL;
static volatile bool         s_running    = false;

static stream_reader_cb_t    s_cb   = NULL;
static void                 *s_ctx  = NULL;
static char                 *s_url  = NULL;

static void stream_task(void *arg)
{
    char *buf = malloc(STREAM_BUF_SIZE);
    if (buf == NULL) {
        ESP_LOGE(TAG, "failed to allocate read buffer");
        vTaskDelete(NULL);
        return;
    }

    esp_http_client_config_t config = {
        .url                        = s_url,
        .skip_cert_common_name_check = true,
    };

    s_client = esp_http_client_init(&config);
    if (s_client == NULL) {
        ESP_LOGE(TAG, "failed to init HTTP client");
        free(buf);
        vTaskDelete(NULL);
        return;
    }

    esp_err_t err = esp_http_client_open(s_client, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP open failed: %s", esp_err_to_name(err));
        esp_http_client_cleanup(s_client);
        s_client = NULL;
        free(buf);
        vTaskDelete(NULL);
        return;
    }

    int content_length = esp_http_client_fetch_headers(s_client);
    int status = esp_http_client_get_status_code(s_client);
    ESP_LOGI(TAG, "HTTP status=%d, content_length=%d", status, content_length);

    if (status < 200 || status >= 300) {
        ESP_LOGE(TAG, "unexpected HTTP status: %d", status);
        esp_http_client_close(s_client);
        esp_http_client_cleanup(s_client);
        s_client = NULL;
        free(buf);
        vTaskDelete(NULL);
        return;
    }

    while (s_running) {
        int read_len = esp_http_client_read(s_client, buf, STREAM_BUF_SIZE);
        if (read_len <= 0) {
            if (read_len == 0) {
                ESP_LOGI(TAG, "stream ended");
            } else {
                ESP_LOGW(TAG, "read error: %d", read_len);
            }
            break;
        }

        if (s_cb) {
            s_cb((const uint8_t *)buf, (size_t)read_len, s_ctx);
        }
    }

    esp_http_client_close(s_client);
    esp_http_client_cleanup(s_client);
    s_client = NULL;
    free(buf);

    ESP_LOGI(TAG, "stream task exiting");
    s_task_handle = NULL;
    vTaskDelete(NULL);
}

esp_err_t stream_reader_init(void)
{
    ESP_LOGI(TAG, "stream_reader_init");
    return ESP_OK;
}

esp_err_t stream_reader_start(const char *url, stream_reader_cb_t cb, void *ctx)
{
    if (url == NULL || cb == NULL) {
        ESP_LOGE(TAG, "invalid args");
        return ESP_ERR_INVALID_ARG;
    }

    if (s_running) {
        ESP_LOGW(TAG, "stream already running, stopping first");
        stream_reader_stop();
    }

    free(s_url);
    s_url = strdup(url);
    if (s_url == NULL) {
        return ESP_ERR_NO_MEM;
    }

    s_cb   = cb;
    s_ctx  = ctx;
    s_running = true;

    BaseType_t ret = xTaskCreate(stream_task, "stream_reader", 8192, NULL, 5, &s_task_handle);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "failed to create task");
        free(s_url);
        s_url = NULL;
        s_running = false;
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "stream started: %s", url);
    return ESP_OK;
}

esp_err_t stream_reader_stop(void)
{
    if (!s_running) {
        return ESP_OK;
    }

    ESP_LOGI(TAG, "stopping stream");
    s_running = false;

    if (s_client) {
        esp_http_client_close(s_client);
    }

    if (s_task_handle) {
        vTaskDelay(pdMS_TO_TICKS(100));
        s_task_handle = NULL;
    }

    free(s_url);
    s_url = NULL;
    s_cb   = NULL;
    s_ctx  = NULL;

    ESP_LOGI(TAG, "stream stopped");
    return ESP_OK;
}
