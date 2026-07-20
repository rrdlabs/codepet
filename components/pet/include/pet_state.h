#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

typedef enum {
    PET_MOOD_IDLE = 0,
    PET_MOOD_HAPPY,
    PET_MOOD_HUNGRY,
    PET_MOOD_SLEEPY,
    PET_MOOD_PLAYING,
    PET_MOOD_SICK,
    PET_MOOD_MAX
} pet_mood_t;

typedef struct {
    uint8_t mood;       /* 0-100 */
    uint8_t energy;     /* 0-100 */
    uint8_t hunger;     /* 0-100 */
    uint8_t hygiene;    /* 0-100 */
    uint32_t age_ticks; /* uptime ticks since last feed */
    uint32_t last_feed;
    uint32_t last_play;
    bool awake;
} pet_state_t;

esp_err_t pet_state_init(void);
esp_err_t pet_state_update(void);
pet_mood_t pet_state_get_mood(void);
const char *pet_state_get_mood_name(void);
uint8_t pet_state_get_energy(void);
uint8_t pet_state_get_hunger(void);
const pet_state_t *pet_state_get(void);
void pet_state_feed(void);
void pet_state_pet(void);
void pet_state_sleep(bool sleep);
