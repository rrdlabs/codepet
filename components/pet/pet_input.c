#include "pet_input.h"
#include "esp_log.h"
#include "lvgl.h"

static const char *TAG = "pet_input";

static pet_input_cb_t s_tap_cb = NULL;
static lv_obj_t *s_surface = NULL;

static void tap_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ESP_LOGI(TAG, "Pet tapped!");
        if (s_tap_cb) {
            s_tap_cb();
        }
    }
}

esp_err_t pet_input_init(lv_obj_t *surface)
{
    if (!surface) return ESP_ERR_INVALID_ARG;

    s_surface = surface;
    lv_obj_add_event_cb(surface, tap_event_cb, LV_EVENT_CLICKED, NULL);

    ESP_LOGI(TAG, "Pet input initialized");
    return ESP_OK;
}

esp_err_t pet_input_scan(void)
{
    /* Touch scanning is handled by LVGL in esp_lvgl_port task */
    return ESP_OK;
}

void pet_input_set_tap_cb(pet_input_cb_t cb)
{
    s_tap_cb = cb;
}
