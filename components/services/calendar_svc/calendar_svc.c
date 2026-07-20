#include "calendar_svc.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include <string.h>
#include <ctype.h>

static const char *TAG = "calendar_svc";
static char s_cal_url[512];
static bool s_configured = false;

esp_err_t calendar_svc_init(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("api_keys", NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open failed: %s", esp_err_to_name(err));
        return ESP_OK;
    }

    size_t len = sizeof(s_cal_url);
    err = nvs_get_str(h, "cal_url", s_cal_url, &len);
    nvs_close(h);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Calendar URL not configured");
        return ESP_OK;
    }

    s_configured = true;
    ESP_LOGI(TAG, "Calendar URL loaded");
    return ESP_OK;
}

static char *ics_unfold_line(char *line)
{
    /* ICS lines may be folded with CRLF + whitespace at start of next line.
       This is a minimal unfold: just strip leading whitespace from continuation. */
    while (*line == ' ' || *line == '\t') {
        line++;
    }
    return line;
}

static void ics_trim(char *s)
{
    int len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ')) {
        s[--len] = '\0';
    }
}

esp_err_t calendar_svc_sync(calendar_event_t *events, uint32_t max_events, uint32_t *count)
{
    *count = 0;
    if (!s_configured || !events || max_events == 0) {
        return ESP_OK;
    }

    esp_http_client_config_t cfg = {
        .url = s_cal_url,
        .timeout_ms = 15000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        ESP_LOGE(TAG, "HTTP client init failed");
        return ESP_FAIL;
    }

    esp_http_client_set_header(client, "Accept", "text/calendar");
    esp_http_client_set_header(client, "User-Agent", "PetPal");

    esp_err_t err = esp_http_client_open(client, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP open failed: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        return err;
    }

    int content_length = esp_http_client_fetch_headers(client);
    int status = esp_http_client_get_status_code(client);

    if (status != 200 || content_length <= 0) {
        ESP_LOGW(TAG, "Calendar fetch failed: status=%d len=%d", status, content_length);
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

    /* Simple line-by-line ICS parser */
    uint32_t n = 0;
    bool in_event = false;
    calendar_event_t cur;
    char *line = strtok(buf, "\n");
    memset(&cur, 0, sizeof(cur));

    while (line && n < max_events) {
        line = ics_unfold_line(line);
        ics_trim(line);

        if (strcmp(line, "BEGIN:VEVENT") == 0) {
            in_event = true;
            memset(&cur, 0, sizeof(cur));
        } else if (strcmp(line, "END:VEVENT") == 0) {
            if (in_event) {
                memcpy(&events[n], &cur, sizeof(calendar_event_t));
                n++;
            }
            in_event = false;
        } else if (in_event) {
            if (strncmp(line, "SUMMARY:", 8) == 0) {
                strlcpy(cur.summary, line + 8, sizeof(cur.summary));
            } else if (strncmp(line, "DTSTART:", 8) == 0) {
                strlcpy(cur.dtstart, line + 8, sizeof(cur.dtstart));
            } else if (strncmp(line, "DTEND:", 6) == 0) {
                strlcpy(cur.dtend, line + 6, sizeof(cur.dtend));
            }
        }

        line = strtok(NULL, "\n");
    }

    free(buf);
    *count = n;
    ESP_LOGI(TAG, "Parsed %lu calendar events", (unsigned long)n);
    return ESP_OK;
}
