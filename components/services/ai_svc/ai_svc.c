#include "ai_svc.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "ai_svc";
static char s_api_key[512];
static char s_endpoint[256];
static char s_model[64];
static bool s_configured = false;

esp_err_t ai_svc_init(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("api_keys", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open failed: %s", esp_err_to_name(err));
        return ESP_OK;
    }

    size_t len = sizeof(s_api_key);
    err = nvs_get_str(h, "ai_key", s_api_key, &len);
    if (err != ESP_OK || strlen(s_api_key) == 0) {
        ESP_LOGW(TAG, "AI API key not configured");
        nvs_close(h);
        return ESP_OK;
    }

    len = sizeof(s_endpoint);
    if (nvs_get_str(h, "ai_endpoint", s_endpoint, &len) != ESP_OK) {
        strlcpy(s_endpoint, "https://api.openai.com/v1/chat/completions", sizeof(s_endpoint));
    }

    len = sizeof(s_model);
    if (nvs_get_str(h, "ai_model", s_model, &len) != ESP_OK) {
        strlcpy(s_model, "gpt-3.5-turbo", sizeof(s_model));
    }
    nvs_close(h);

    s_configured = true;
    ESP_LOGI(TAG, "AI service configured (model: %s)", s_model);
    return ESP_OK;
}

esp_err_t ai_svc_send(const char *prompt, ai_response_cb_t cb)
{
    if (!s_configured) {
        if (cb) {
            cb("AI service not configured. Add your API key in settings.");
        }
        return ESP_OK;
    }

    if (!prompt || !cb) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Build JSON request body */
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "model", s_model);

    cJSON *messages = cJSON_AddArrayToObject(root, "messages");
    cJSON *msg = cJSON_CreateObject();
    cJSON_AddStringToObject(msg, "role", "user");
    cJSON_AddStringToObject(msg, "content", prompt);
    cJSON_AddItemToArray(messages, msg);

    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!body) {
        return ESP_ERR_NO_MEM;
    }

    esp_http_client_config_t cfg = {
        .url = s_endpoint,
        .timeout_ms = 30000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        free(body);
        return ESP_FAIL;
    }

    char auth_hdr[540];
    snprintf(auth_hdr, sizeof(auth_hdr), "Bearer %s", s_api_key);
    esp_http_client_set_header(client, "Authorization", auth_hdr);
    esp_http_client_set_header(client, "Content-Type", "application/json");

    esp_err_t err = esp_http_client_open(client, -1);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP open failed: %s", esp_err_to_name(err));
        free(body);
        esp_http_client_cleanup(client);
        return err;
    }

    int written = esp_http_client_write(client, body, strlen(body));
    free(body);

    if (written <= 0) {
        ESP_LOGE(TAG, "HTTP write failed");
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return ESP_FAIL;
    }

    int content_length = esp_http_client_fetch_headers(client);
    int status = esp_http_client_get_status_code(client);

    if (status != 200) {
        ESP_LOGW(TAG, "AI API returned %d", status);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        cb("AI service error: request failed");
        return ESP_OK;
    }

    if (content_length <= 0) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        cb("AI service returned empty response");
        return ESP_OK;
    }

    char *buf = calloc(1, content_length + 1);
    if (!buf) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        cb("AI service: out of memory");
        return ESP_ERR_NO_MEM;
    }

    int read_len = esp_http_client_read(client, buf, content_length);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    if (read_len <= 0) {
        free(buf);
        cb("AI service: failed to read response");
        return ESP_OK;
    }

    cJSON *resp = cJSON_Parse(buf);
    free(buf);
    if (!resp) {
        cb("AI service: failed to parse response");
        return ESP_OK;
    }

    cJSON *choices = cJSON_GetObjectItem(resp, "choices");
    const char *content = NULL;
    if (choices && cJSON_IsArray(choices) && cJSON_GetArraySize(choices) > 0) {
        cJSON *first = cJSON_GetArrayItem(choices, 0);
        cJSON *message = cJSON_GetObjectItem(first, "message");
        if (message) {
            cJSON *c = cJSON_GetObjectItem(message, "content");
            if (c && cJSON_IsString(c)) {
                content = c->valuestring;
            }
        }
    }

    if (content) {
        cb(content);
    } else {
        cb("AI service: no content in response");
    }

    cJSON_Delete(resp);
    return ESP_OK;
}
