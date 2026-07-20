#include "pet_state.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <string.h>

static const char *TAG = "pet_state";

static pet_state_t s_state;

esp_err_t pet_state_init(void)
{
    memset(&s_state, 0, sizeof(s_state));
    s_state.mood = 60;
    s_state.energy = 70;
    s_state.hunger = 50;
    s_state.hygiene = 80;
    s_state.awake = true;
    s_state.last_feed = esp_timer_get_time() / 1000000;
    s_state.last_play = esp_timer_get_time() / 1000000;
    ESP_LOGI(TAG, "Pet state initialized: mood=%d energy=%d hunger=%d",
             s_state.mood, s_state.energy, s_state.hunger);
    return ESP_OK;
}

esp_err_t pet_state_update(void)
{
    uint32_t now = esp_timer_get_time() / 1000000;
    uint32_t elapsed = now - s_state.last_feed;

    /* Decay hunger: lose ~1 point every 30 seconds */
    if (s_state.hunger > 0 && elapsed > 0) {
        s_state.hunger = (elapsed > s_state.hunger * 30) ? 0 : s_state.hunger - (elapsed / 30);
    }

    /* Energy management */
    if (s_state.awake) {
        if (s_state.energy > 10) {
            s_state.energy -= 1;
        }
    } else {
        /* Sleeping restores energy */
        if (s_state.energy < 100) {
            s_state.energy += 2;
            if (s_state.energy > 100) s_state.energy = 100;
        }
    }

    /* Mood logic */
    if (s_state.hunger < 15) {
        s_state.mood = PET_MOOD_HUNGRY;
    } else if (s_state.energy < 15) {
        s_state.mood = PET_MOOD_SLEEPY;
    } else if (!s_state.awake) {
        s_state.mood = PET_MOOD_SLEEPY;
    } else if (s_state.hunger < 5 && elapsed > 60) {
        s_state.mood = PET_MOOD_SICK;
    } else if (s_state.hunger > 50 && s_state.energy > 40) {
        s_state.mood = PET_MOOD_HAPPY;
    } else {
        s_state.mood = PET_MOOD_IDLE;
    }

    /* Hygiene slowly decays */
    if (s_state.hygiene > 0) {
        s_state.hygiene -= 1;
    }

    return ESP_OK;
}

pet_mood_t pet_state_get_mood(void)
{
    return s_state.mood;
}

const char *pet_state_get_mood_name(void)
{
    static const char *names[] = {
        "Idle", "Happy", "Hungry", "Sleepy", "Playing", "Sick"
    };
    if (s_state.mood < PET_MOOD_MAX) {
        return names[s_state.mood];
    }
    return "Unknown";
}

uint8_t pet_state_get_energy(void)
{
    return s_state.energy;
}

uint8_t pet_state_get_hunger(void)
{
    return s_state.hunger;
}

const pet_state_t *pet_state_get(void)
{
    return &s_state;
}

void pet_state_feed(void)
{
    s_state.hunger = 100;
    s_state.mood = PET_MOOD_HAPPY;
    s_state.last_feed = esp_timer_get_time() / 1000000;
    ESP_LOGI(TAG, "Pet fed! Hunger=%d", s_state.hunger);
}

void pet_state_pet(void)
{
    if (s_state.mood < 95) {
        s_state.mood += 5;
    } else {
        s_state.mood = 100;
    }
    s_state.last_play = esp_timer_get_time() / 1000000;
    ESP_LOGI(TAG, "Pet petted! Mood=%d", s_state.mood);
}

void pet_state_sleep(bool sleep)
{
    s_state.awake = !sleep;
    if (sleep) {
        s_state.mood = PET_MOOD_SLEEPY;
    }
    ESP_LOGI(TAG, "Pet %s", sleep ? "sleeping" : "awake");
}
