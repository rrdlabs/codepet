#include "pet_anim.h"
#include "pet_state.h"
#include "esp_log.h"
#include "lvgl.h"

static const char *TAG = "pet_anim";

static lv_obj_t *s_face = NULL;
static lv_obj_t *s_left_eye = NULL;
static lv_obj_t *s_right_eye = NULL;
static lv_obj_t *s_left_pupil = NULL;
static lv_obj_t *s_right_pupil = NULL;
static lv_obj_t *s_mouth = NULL;
static pet_mood_t s_current_mood = PET_MOOD_IDLE;
static lv_anim_t s_bob_anim;

static void pet_bob_cb(void *var, int32_t val)
{
    lv_obj_set_y((lv_obj_t *)var, val);
}

static void setup_idle_eyes(void)
{
    /* Open oval eyes with pupils */
    lv_obj_set_size(s_left_eye, 20, 24);
    lv_obj_set_size(s_right_eye, 20, 24);
    lv_obj_set_style_bg_color(s_left_eye, lv_color_white(), 0);
    lv_obj_set_style_bg_color(s_right_eye, lv_color_white(), 0);
    lv_obj_set_style_radius(s_left_eye, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_radius(s_right_eye, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(s_left_eye, 0, 0);
    lv_obj_set_style_border_width(s_right_eye, 0, 0);
    lv_obj_set_style_opa(s_left_eye, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(s_right_eye, LV_OPA_COVER, 0);

    lv_obj_set_size(s_left_pupil, 8, 8);
    lv_obj_set_size(s_right_pupil, 8, 8);
    lv_obj_set_style_bg_color(s_left_pupil, lv_color_black(), 0);
    lv_obj_set_style_bg_color(s_right_pupil, lv_color_black(), 0);
    lv_obj_set_style_radius(s_left_pupil, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_radius(s_right_pupil, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_opa(s_left_pupil, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(s_right_pupil, LV_OPA_COVER, 0);

    lv_obj_set_style_bg_color(s_mouth, lv_color_white(), 0);
    lv_obj_set_size(s_mouth, 24, 3);
    lv_obj_set_style_radius(s_mouth, 2, 0);
    lv_obj_set_style_opa(s_mouth, LV_OPA_COVER, 0);
    lv_obj_align(s_mouth, LV_ALIGN_CENTER, 0, 24);
}

esp_err_t pet_anim_init(lv_obj_t *parent)
{
    if (!parent) return ESP_ERR_INVALID_ARG;

    s_face = lv_obj_create(parent);
    lv_obj_set_size(s_face, 180, 180);
    lv_obj_set_style_bg_opa(s_face, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_face, 0, 0);
    lv_obj_set_style_pad_all(s_face, 0, 0);
    lv_obj_set_style_shadow_width(s_face, 0, 0);
    lv_obj_clear_flag(s_face, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(s_face);

    /* Left eye */
    s_left_eye = lv_obj_create(s_face);
    lv_obj_set_style_bg_opa(s_left_eye, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_left_eye, 0, 0);
    lv_obj_set_style_shadow_width(s_left_eye, 0, 0);
    lv_obj_set_style_pad_all(s_left_eye, 0, 0);
    lv_obj_align(s_left_eye, LV_ALIGN_CENTER, -30, -10);

    /* Right eye */
    s_right_eye = lv_obj_create(s_face);
    lv_obj_set_style_bg_opa(s_right_eye, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_right_eye, 0, 0);
    lv_obj_set_style_shadow_width(s_right_eye, 0, 0);
    lv_obj_set_style_pad_all(s_right_eye, 0, 0);
    lv_obj_align(s_right_eye, LV_ALIGN_CENTER, 30, -10);

    /* Left pupil */
    s_left_pupil = lv_obj_create(s_left_eye);
    lv_obj_set_style_bg_opa(s_left_pupil, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_left_pupil, 0, 0);
    lv_obj_set_style_shadow_width(s_left_pupil, 0, 0);
    lv_obj_set_style_pad_all(s_left_pupil, 0, 0);
    lv_obj_center(s_left_pupil);

    /* Right pupil */
    s_right_pupil = lv_obj_create(s_right_eye);
    lv_obj_set_style_bg_opa(s_right_pupil, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_right_pupil, 0, 0);
    lv_obj_set_style_shadow_width(s_right_pupil, 0, 0);
    lv_obj_set_style_pad_all(s_right_pupil, 0, 0);
    lv_obj_center(s_right_pupil);

    /* Mouth */
    s_mouth = lv_obj_create(s_face);
    lv_obj_set_style_bg_opa(s_mouth, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_mouth, 0, 0);
    lv_obj_set_style_shadow_width(s_mouth, 0, 0);
    lv_obj_set_style_pad_all(s_mouth, 0, 0);

    setup_idle_eyes();

    /* Gentle bob animation */
    lv_anim_init(&s_bob_anim);
    lv_anim_set_var(&s_bob_anim, s_face);
    lv_anim_set_values(&s_bob_anim, 0, -4);
    lv_anim_set_time(&s_bob_anim, 1500);
    lv_anim_set_playback_time(&s_bob_anim, 1500);
    lv_anim_set_exec_cb(&s_bob_anim, pet_bob_cb);
    lv_anim_set_path_cb(&s_bob_anim, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&s_bob_anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&s_bob_anim);

    ESP_LOGI(TAG, "Pet animation initialized");
    return ESP_OK;
}

esp_err_t pet_anim_update(void)
{
    if (!s_face) return ESP_OK;

    pet_mood_t mood = pet_state_get_mood();
    if (mood != s_current_mood) {
        pet_anim_set_state(mood);
    }
    return ESP_OK;
}

esp_err_t pet_anim_set_state(pet_mood_t mood)
{
    if (!s_face) return ESP_ERR_INVALID_STATE;
    s_current_mood = mood;

    switch (mood) {
    case PET_MOOD_HAPPY:
        /* Squinted happy eyes - thin horizontal slits */
        lv_obj_set_size(s_left_eye, 22, 6);
        lv_obj_set_size(s_right_eye, 22, 6);
        lv_obj_set_style_radius(s_left_eye, 8, 0);
        lv_obj_set_style_radius(s_right_eye, 8, 0);
        lv_obj_set_style_bg_color(s_left_eye, lv_color_make(0xFF, 0xFF, 0x00), 0);
        lv_obj_set_style_bg_color(s_right_eye, lv_color_make(0xFF, 0xFF, 0x00), 0);
        lv_obj_add_flag(s_left_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_right_pupil, LV_OBJ_FLAG_HIDDEN);
        /* Big smile */
        lv_obj_set_size(s_mouth, 30, 12);
        lv_obj_set_style_bg_color(s_mouth, lv_color_make(0xFF, 0x66, 0x66), 0);
        lv_obj_set_style_radius(s_mouth, 16, 0);
        lv_obj_align(s_mouth, LV_ALIGN_CENTER, 0, 22);
        break;

    case PET_MOOD_HUNGRY:
        /* Droopy sad eyes */
        lv_obj_set_size(s_left_eye, 18, 22);
        lv_obj_set_size(s_right_eye, 18, 22);
        lv_obj_set_style_bg_color(s_left_eye, lv_color_white(), 0);
        lv_obj_set_style_bg_color(s_right_eye, lv_color_white(), 0);
        lv_obj_set_style_radius(s_left_eye, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_radius(s_right_eye, LV_RADIUS_CIRCLE, 0);
        lv_obj_remove_flag(s_left_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_right_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(s_left_pupil, 8, 8);
        lv_obj_set_size(s_right_pupil, 8, 8);
        /* Frown */
        lv_obj_set_size(s_mouth, 20, 4);
        lv_obj_set_style_bg_color(s_mouth, lv_color_make(0xFF, 0x88, 0x88), 0);
        lv_obj_set_style_radius(s_mouth, 2, 0);
        lv_obj_align(s_mouth, LV_ALIGN_CENTER, 0, 28);
        break;

    case PET_MOOD_SLEEPY:
        /* Closed eyes - horizontal lines */
        lv_obj_set_size(s_left_eye, 20, 3);
        lv_obj_set_size(s_right_eye, 20, 3);
        lv_obj_set_style_bg_color(s_left_eye, lv_color_make(0xAA, 0xAA, 0xFF), 0);
        lv_obj_set_style_bg_color(s_right_eye, lv_color_make(0xAA, 0xAA, 0xFF), 0);
        lv_obj_set_style_radius(s_left_eye, 2, 0);
        lv_obj_set_style_radius(s_right_eye, 2, 0);
        lv_obj_add_flag(s_left_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_right_pupil, LV_OBJ_FLAG_HIDDEN);
        /* Small peaceful mouth */
        lv_obj_set_size(s_mouth, 14, 3);
        lv_obj_set_style_bg_color(s_mouth, lv_color_make(0xAA, 0xAA, 0xFF), 0);
        lv_obj_set_style_radius(s_mouth, 2, 0);
        lv_obj_align(s_mouth, LV_ALIGN_CENTER, 0, 24);
        break;

    case PET_MOOD_PLAYING:
        /* Big excited eyes */
        lv_obj_set_size(s_left_eye, 24, 28);
        lv_obj_set_size(s_right_eye, 24, 28);
        lv_obj_set_style_bg_color(s_left_eye, lv_color_make(0x00, 0xDD, 0xFF), 0);
        lv_obj_set_style_bg_color(s_right_eye, lv_color_make(0x00, 0xDD, 0xFF), 0);
        lv_obj_set_style_radius(s_left_eye, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_radius(s_right_eye, LV_RADIUS_CIRCLE, 0);
        lv_obj_remove_flag(s_left_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_right_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(s_left_pupil, 10, 10);
        lv_obj_set_size(s_right_pupil, 10, 10);
        /* Open mouth */
        lv_obj_set_size(s_mouth, 16, 16);
        lv_obj_set_style_bg_color(s_mouth, lv_color_make(0xFF, 0x66, 0x66), 0);
        lv_obj_set_style_radius(s_mouth, LV_RADIUS_CIRCLE, 0);
        lv_obj_align(s_mouth, LV_ALIGN_CENTER, 0, 24);
        break;

    case PET_MOOD_SICK:
        /* Spiral/dizzy look */
        lv_obj_set_size(s_left_eye, 18, 18);
        lv_obj_set_size(s_right_eye, 18, 18);
        lv_obj_set_style_bg_color(s_left_eye, lv_color_make(0xCC, 0xCC, 0xCC), 0);
        lv_obj_set_style_bg_color(s_right_eye, lv_color_make(0xCC, 0xCC, 0xCC), 0);
        lv_obj_set_style_radius(s_left_eye, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_radius(s_right_eye, LV_RADIUS_CIRCLE, 0);
        lv_obj_remove_flag(s_left_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_right_pupil, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(s_left_pupil, 12, 12);
        lv_obj_set_size(s_right_pupil, 12, 12);
        lv_obj_set_style_bg_color(s_left_pupil, lv_color_make(0xFF, 0xFF, 0x00), 0);
        lv_obj_set_style_bg_color(s_right_pupil, lv_color_make(0xFF, 0xFF, 0x00), 0);
        /* Wavy mouth */
        lv_obj_set_size(s_mouth, 24, 4);
        lv_obj_set_style_bg_color(s_mouth, lv_color_make(0x88, 0x88, 0x88), 0);
        lv_obj_set_style_radius(s_mouth, 6, 0);
        lv_obj_align(s_mouth, LV_ALIGN_CENTER, 0, 24);
        break;

    case PET_MOOD_IDLE:
    default:
        setup_idle_eyes();
        break;
    }

    return ESP_OK;
}

lv_obj_t *pet_anim_get_obj(void)
{
    return s_face;
}
