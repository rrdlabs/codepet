#include "github_svc.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "github_svc";
static char s_token[256];
static char s_username[64];
static bool s_configured = false;

esp_err_t github_svc_init(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("api_keys", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open failed: %s", esp_err_to_name(err));
        return ESP_OK;
    }

    size_t len = sizeof(s_token);
    err = nvs_get_str(h, "github_token", s_token, &len);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "GitHub token not configured");
        nvs_close(h);
        return ESP_OK;
    }

    len = sizeof(s_username);
    err = nvs_get_str(h, "github_user", s_username, &len);
    if (err != ESP_OK) {
        strlcpy(s_username, "octocat", sizeof(s_username));
    }
    nvs_close(h);

    s_configured = true;
    ESP_LOGI(TAG, "GitHub token loaded for user %s", s_username);
    return ESP_OK;
}

esp_err_t github_svc_check(github_event_t *events, uint32_t max_events, uint32_t *count)
{
    *count = 0;
    if (!s_configured || !events || max_events == 0) {
        return ESP_OK;
    }

    char url[192];
    snprintf(url, sizeof(url), "https://api.github.com/users/%s/events", s_username);

    esp_http_client_config_t cfg = {
        .url = url,
        .timeout_ms = 10000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        ESP_LOGE(TAG, "HTTP client init failed");
        return ESP_FAIL;
    }

    char auth_hdr[320];
    snprintf(auth_hdr, sizeof(auth_hdr), "token %s", s_token);
    esp_http_client_set_header(client, "Authorization", auth_hdr);
    esp_http_client_set_header(client, "Accept", "application/vnd.github.v3+json");
    esp_http_client_set_header(client, "User-Agent", "PetPal");

    esp_err_t err = esp_http_client_open(client, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP open failed: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        return err;
    }

    int content_length = esp_http_client_fetch_headers(client);
    int status = esp_http_client_get_status_code(client);

    if (status != 200) {
        ESP_LOGW(TAG, "GitHub API returned %d", status);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return ESP_OK;
    }

    if (content_length <= 0) {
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
    if (!root || !cJSON_IsArray(root)) {
        cJSON_Delete(root);
        return ESP_OK;
    }

    uint32_t n = 0;
    int arr_size = cJSON_GetArraySize(root);
    for (int i = 0; i < arr_size && n < max_events; i++) {
        cJSON *item = cJSON_GetArrayItem(root, i);
        if (!item) continue;

        cJSON *type_json = cJSON_GetObjectItem(item, "type");
        if (!type_json || !cJSON_IsString(type_json)) continue;

        github_event_t *ev = &events[n];
        memset(ev, 0, sizeof(*ev));

        strlcpy(ev->type, type_json->valuestring, sizeof(ev->type));

        cJSON *repo_json = cJSON_GetObjectItem(item, "repo");
        if (repo_json) {
            cJSON *name_json = cJSON_GetObjectItem(repo_json, "name");
            if (name_json && cJSON_IsString(name_json)) {
                strlcpy(ev->repo, name_json->valuestring, sizeof(ev->repo));
            }
        }

        if (strcmp(ev->type, "PushEvent") == 0) {
            cJSON *payload = cJSON_GetObjectItem(item, "payload");
            if (payload) {
                cJSON *commits = cJSON_GetObjectItem(payload, "commits");
                if (commits && cJSON_IsArray(commits)) {
                    cJSON *first = cJSON_GetArrayItem(commits, 0);
                    if (first) {
                        cJSON *msg = cJSON_GetObjectItem(first, "message");
                        if (msg && cJSON_IsString(msg)) {
                            strlcpy(ev->message, msg->valuestring, sizeof(ev->message));
                        }
                    }
                }
            }
        } else if (strcmp(ev->type, "IssuesEvent") == 0) {
            cJSON *payload = cJSON_GetObjectItem(item, "payload");
            if (payload) {
                cJSON *issue = cJSON_GetObjectItem(payload, "issue");
                if (issue) {
                    cJSON *title = cJSON_GetObjectItem(issue, "title");
                    if (title && cJSON_IsString(title)) {
                        snprintf(ev->message, sizeof(ev->message), "%s", title->valuestring);
                    }
                }
            }
        } else if (strcmp(ev->type, "IssueCommentEvent") == 0) {
            cJSON *payload = cJSON_GetObjectItem(item, "payload");
            if (payload) {
                cJSON *comment = cJSON_GetObjectItem(payload, "comment");
                if (comment) {
                    cJSON *body = cJSON_GetObjectItem(comment, "body");
                    if (body && cJSON_IsString(body)) {
                        strlcpy(ev->message, body->valuestring, sizeof(ev->message));
                    }
                }
            }
        }

        n++;
    }

    cJSON_Delete(root);
    *count = n;
    ESP_LOGI(TAG, "Got %lu GitHub events", (unsigned long)n);
    return ESP_OK;
}
