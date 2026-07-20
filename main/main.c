/*
 * PetPal - main.c
 *
 * Entry point: hardware init, boot animation, tone, then launch
 * pet state machine, UI, services, and main update loop.
 */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"

#include "board_hw.h"
#include "pin_config.h"

#include "lvgl.h"
#include "esp_lvgl_port.h"

/* Boot animation */
#include "boot_anim.h"

/* Audio playback */
#include "bsp/esp32_s3_touch_amoled_1_8.h"
#include "esp_codec_dev.h"
#include <math.h>
#include "esp_heap_caps.h"

/* Pet subsystem */
#include "pet_state.h"
#include "pet_anim.h"
#include "pet_ai.h"
#include "pet_input.h"

/* UI subsystem */
#include "ui_manager.h"

/* Services */
#include "wifi_prov.h"
#include "ntp_svc.h"
#include "notify_svc.h"
#include "shell.h"

/* Media */
#include "audio_player.h"

static const char *TAG = "main";

/* Board hardware context - global for all modules */
board_hw_ctx_t g_board;

/* ============================================================
 * Boot Tone - simple sine wave via ES8311
 * ============================================================ */
static void play_boot_tone(board_hw_ctx_t *ctx)
{
    ESP_LOGI(TAG, "Playing boot tone");

    esp_codec_dev_handle_t spk = ctx->audio_handle;
    if (!spk) {
        ESP_LOGW(TAG, "No audio codec handle, skipping tone");
        return;
    }

    esp_codec_dev_set_out_vol(spk, 50);

    int sample_rate = 44100;
    int duration_ms = 200;
    int samples = sample_rate * duration_ms / 1000;
    int16_t *buf = heap_caps_malloc(samples * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) {
        ESP_LOGW(TAG, "Failed to allocate tone buffer");
        return;
    }

    float notes[] = {440.0f, 554.37f, 659.25f};
    for (int n = 0; n < 3; n++) {
        for (int i = 0; i < samples; i++) {
            float t = (float)i / (float)sample_rate;
            float val = sinf(2.0f * 3.14159f * notes[n] * t);
            float env = 1.0f - ((float)i / (float)samples);
            buf[i] = (int16_t)(val * env * 16000);
        }
        esp_codec_dev_write(spk, (uint8_t *)buf, samples * sizeof(int16_t));
    }

    heap_caps_free(buf);
    ESP_LOGI(TAG, "Boot tone complete");
}

/* ============================================================
 * Boot Animation - LVGL-based animated splash
 * ============================================================ */
static void run_boot_animation(board_hw_ctx_t *ctx)
{
    ESP_LOGI(TAG, "Starting boot animation");

    bsp_display_lock(0);

    lv_obj_t *scr = lv_display_get_screen_active(ctx->lv_display);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "PetPal");
    lv_obj_set_style_text_color(title, lv_color_make(0x00, 0xFF, 0xAA), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_32, 0);
    lv_obj_center(title);

    lv_obj_t *spinner = lv_spinner_create(scr);
    lv_obj_set_size(spinner, 40, 40);
    lv_obj_align(spinner, LV_ALIGN_CENTER, 0, 50);
    lv_obj_set_style_arc_color(spinner, lv_color_make(0x00, 0xCC, 0x88), LV_PART_INDICATOR);

    lv_obj_t *status = lv_label_create(scr);
    lv_label_set_text(status, "Initializing hardware...");
    lv_obj_set_style_text_color(status, lv_color_make(0x88, 0x88, 0x88), 0);
    lv_obj_set_style_text_font(status, &lv_font_montserrat_14, 0);
    lv_obj_align(status, LV_ALIGN_CENTER, 0, 110);

    bsp_display_unlock();

    const char *messages[] = {
        "Initializing hardware...",
        "Loading display drivers...",
        "Checking sensors...",
        "Starting audio...",
        "Connecting to network...",
        "Ready!",
    };
    int num_msgs = sizeof(messages) / sizeof(messages[0]);

    for (int i = 0; i < num_msgs; i++) {
        bsp_display_lock(0);
        lv_label_set_text(status, messages[i]);
        bsp_display_unlock();
        vTaskDelay(pdMS_TO_TICKS(400));
    }

    bsp_display_lock(0);
    lv_obj_set_style_opa(scr, LV_OPA_TRANSP, 0);
    bsp_display_unlock();

    ESP_LOGI(TAG, "Boot animation complete");
}

/* ============================================================
 * Pet AI event callback
 * ============================================================ */
static void pet_ai_event_handler(const char *event, void *data)
{
    ESP_LOGI(TAG, "Pet AI event: %s", event);
    if (strcmp(event, "pet_hungry") == 0) {
        notify_svc_send("PetPal", "Your pet is hungry!");
    } else if (strcmp(event, "pet_sleepy") == 0) {
        notify_svc_send("PetPal", "Your pet is sleepy...");
    } else if (strcmp(event, "pet_bored") == 0) {
        notify_svc_send("PetPal", "Your pet wants to play!");
    }
}

/* ============================================================
 * Main Application Entry
 * ============================================================ */
void app_main(void)
{
    ESP_LOGI(TAG, "PetPal starting...");
    ESP_LOGI(TAG, "ESP-IDF: %s", esp_get_idf_version());

    /* ---- Phase 1: Hardware Init ---- */
    esp_err_t ret = board_hw_init(&g_board);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Hardware init failed: %s", esp_err_to_name(ret));
        while (1) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
    ESP_LOGI(TAG, "Hardware initialized");

    /* ---- Phase 2: Boot Animation ---- */
    run_boot_animation(&g_board);

    /* ---- Phase 3: Boot Tone ---- */
    play_boot_tone(&g_board);

    /* ---- Phase 4: Initialize Subsystems ---- */
    ESP_LOGI(TAG, "Initializing subsystems...");

    /* Pet state machine + AI */
    pet_state_init();
    pet_ai_init(pet_ai_event_handler);
    ESP_LOGI(TAG, "Pet subsystem ready");

    /* Notifications */
    notify_svc_init();

    /* WiFi provisioning (captive portal) */
    wifi_prov_init();
    wifi_prov_start();

    /* NTP time sync */
    ntp_svc_init();
    ntp_svc_sync();

    /* Audio player */
    audio_player_init();

    /* Shell (local mode, can connect to remote host via TCP) */
    shell_init(SHELL_MODE_LOCAL);
    ESP_LOGI(TAG, "Shell ready");

    /* ---- Phase 5: UI Init ---- */
    ESP_LOGI(TAG, "Initializing UI...");
    bsp_display_lock(0);
    lv_obj_t *scr = lv_display_get_screen_active(g_board.lv_display);
    ui_manager_init(scr);
    bsp_display_unlock();
    ESP_LOGI(TAG, "UI ready");

    /* ---- Phase 6: Main Application Loop ---- */
    ESP_LOGI(TAG, "Entering main loop");

    while (1) {
        /* Update pet state + AI + animations */
        pet_state_update();
        pet_ai_process();
        pet_input_scan();

        /* Update UI */
        bsp_display_lock(0);
        ui_manager_update();
        bsp_display_unlock();

        /* Heartbeat every ~10 seconds */
        static int heartbeat = 0;
        if (heartbeat++ % 100 == 0) {
            ESP_LOGI(TAG, "Heartbeat | Battery: %"PRIu32" mV | Mood: %s | Energy: %d | Hunger: %d",
                     board_hw_get_battery_mv(&g_board),
                     pet_state_get_mood_name(),
                     pet_state_get_energy(),
                     pet_state_get_hunger());
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
