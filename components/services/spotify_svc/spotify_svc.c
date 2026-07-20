#include "spotify_svc.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "spotify_svc";
static char s_token[512];
static bool s_configured = false;

esp_err_t spotify_svc_init(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("api_keys", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open failed: %s", esp_err_to_name(err));
        s_configured = false;
        return ESP_OK;
    }

    size_t len = sizeof(s_token);
    err = nvs_get_str(h, "spotify_token", s_token, &len);
    nvs_close(h);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Spotify token not found");
        s_configured = false;
    } else {
        s_configured = true;
        ESP_LOGI(TAG, "Spotify token loaded");
    }

    return ESP_OK;
}

esp_err_t spotify_svc_connect(void)
{
    if (!s_configured) {
        return ESP_ERR_NOT_FOUND;
    }

    esp_http_client_config_t cfg = {
        .url = "https://api.spotify.com/v1/me/player/currently-playing",
        .timeout_ms = 10000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        ESP_LOGE(TAG, "HTTP client init failed");
        return ESP_FAIL;
    }

    char auth_hdr[530];
    snprintf(auth_hdr, sizeof(auth_hdr), "Bearer %s", s_token);
    esp_http_client_set_header(client, "Authorization", auth_hdr);

    esp_err_t err = esp_http_client_open(client, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP open failed: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        return err;
    }

    int content_length = esp_http_client_fetch_headers(client);
    int status = esp_http_client_get_status_code(client);

    if (status == 204 || content_length <= 0) {
        ESP_LOGI(TAG, "Nothing currently playing (status %d)", status);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return ESP_OK;
    }

    if (status != 200) {
        ESP_LOGW(TAG, "Spotify API returned %d", status);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return ESP_OK;
    }

    char *buf = calloc(1, content_length + 1);
    if (!buf) {
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return ESP_ERR_NO_MEM;
    }

    int read_len = esp_http_client_read(client, buf, content_length);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    if (read_len <= 0) {
        free(buf);
        return ESP_OK;
    }

    cJSON *root = cJSON_Parse(buf);
    free(buf);
    if (!root) {
        ESP_LOGW(TAG, "Failed to parse Spotify response");
        return ESP_OK;
    }

    cJSON *item = cJSON_GetObjectItem(root, "item");
    if (!item) {
        ESP_LOGI(TAG, "No track info in response");
        cJSON_Delete(root);
        return ESP_OK;
    }

    cJSON *name = cJSON_GetObjectItem(item, "name");
    cJSON *artists = cJSON_GetObjectItem(item, "artists");
    char artist_name[128] = {0};

    if (artists && cJSON_IsArray(artists) && cJSON_GetArraySize(artists) > 0) {
        cJSON *first_artist = cJSON_GetArrayItem(artists, 0);
        cJSON *a_name = cJSON_GetObjectItem(first_artist, "name");
        if (a_name && cJSON_IsString(a_name)) {
            strlcpy(artist_name, a_name->valuestring, sizeof(artist_name));
        }
    }

    if (name && cJSON_IsString(name)) {
        ESP_LOGI(TAG, "Now playing: %s - %s", name->valuestring, artist_name);
    } else {
        ESP_LOGI(TAG, "Track info incomplete");
    }

    cJSON_Delete(root);
    return ESP_OK;
}
