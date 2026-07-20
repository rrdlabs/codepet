#include "pet_ai.h"
#include "pet_state.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "pet_ai";

static pet_ai_event_cb_t s_event_cb = NULL;
static uint32_t s_last_check = 0;

esp_err_t pet_ai_init(pet_ai_event_cb_t cb)
{
    s_event_cb = cb;
    s_last_check = esp_timer_get_time() / 1000000;
    ESP_LOGI(TAG, "Pet AI initialized");
    return ESP_OK;
}

esp_err_t pet_ai_process(void)
{
    uint32_t now = esp_timer_get_time() / 1000000;

    /* Only check every 2 seconds */
    if ((now - s_last_check) < 2) {
        return ESP_OK;
    }
    s_last_check = now;

    const pet_state_t *state = pet_state_get();

    /* Hunger check */
    if (state->hunger < 10 && s_event_cb) {
        s_event_cb("pet_hungry", NULL);
    }

    /* Energy check */
    if (state->energy < 10 && state->awake && s_event_cb) {
        s_event_cb("pet_sleepy", NULL);
    }

    /* Boredom check - hasn't been played with in 60 seconds */
    uint32_t since_play = now - state->last_play;
    if (since_play > 60 && state->hunger > 20 && state->energy > 20 && s_event_cb) {
        s_event_cb("pet_bored", NULL);
    }

    return ESP_OK;
}
