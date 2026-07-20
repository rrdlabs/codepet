#include <string.h>
#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "notify_svc.h"

static const char *TAG = "notify_svc";

static notify_entry_t s_entries[NOTIFY_SVC_MAX_ENTRIES];

esp_err_t notify_svc_init(void)
{
    memset(s_entries, 0, sizeof(s_entries));
    ESP_LOGI(TAG, "Notification service initialized");
    return ESP_OK;
}

esp_err_t notify_svc_send(const char *title, const char *body)
{
    if (!title || !body) {
        return ESP_ERR_INVALID_ARG;
    }

    int slot = -1;
    for (int i = 0; i < NOTIFY_SVC_MAX_ENTRIES; i++) {
        if (s_entries[i].title[0] == '\0') {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = 0;
    }

    memset(&s_entries[slot], 0, sizeof(notify_entry_t));
    strncpy(s_entries[slot].title, title, NOTIFY_SVC_TITLE_LEN - 1);
    strncpy(s_entries[slot].body, body, NOTIFY_SVC_BODY_LEN - 1);
    s_entries[slot].timestamp = (uint32_t)(esp_timer_get_time() / 1000000);
    s_entries[slot].unread = true;

    ESP_LOGI(TAG, "Notification added: %s", title);
    return ESP_OK;
}

int notify_svc_count_unread(void)
{
    int count = 0;
    for (int i = 0; i < NOTIFY_SVC_MAX_ENTRIES; i++) {
        if (s_entries[i].title[0] != '\0' && s_entries[i].unread) {
            count++;
        }
    }
    return count;
}

const notify_entry_t *notify_svc_get(int index)
{
    if (index < 0 || index >= NOTIFY_SVC_MAX_ENTRIES) {
        return NULL;
    }
    return &s_entries[index];
}

esp_err_t notify_svc_mark_read(int index)
{
    if (index < 0 || index >= NOTIFY_SVC_MAX_ENTRIES) {
        return ESP_ERR_INVALID_ARG;
    }
    s_entries[index].unread = false;
    return ESP_OK;
}
