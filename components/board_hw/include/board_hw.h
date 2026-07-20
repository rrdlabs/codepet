#pragma once

#include "esp_err.h"
#include "esp_lcd_panel_ops.h"
#include "driver/i2c_master.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 * Board Hardware Context
 *
 * Holds all handles returned by subsystem init functions so the
 * application can access every peripheral through one structure.
 * ============================================================ */
typedef struct {
    /* I2C bus */
    i2c_master_bus_handle_t  i2c_bus;

    /* Display */
    esp_lcd_panel_handle_t   panel;
    esp_lcd_panel_io_handle_t panel_io;

    /* Touch */
    void                    *touch_indev;

    /* LVGL */
    void                    *lv_display;

    /* IMU (QMI8658) - raw handle for later read calls */
    void                    *imu_handle;

    /* RTC (PCF85063) */
    void                    *rtc_handle;

    /* PMU (AXP2101) */
    void                    *pmu_handle;

    /* Audio codec (ES8311) */
    void                    *audio_handle;

    /* SD card mounted flag */
    bool                     sd_mounted;

    /* Board ready flag */
    bool                     ready;
} board_hw_ctx_t;

/* ============================================================
 * board_hw_init
 *
 * Full hardware bring-up sequence:
 *   1. I2C bus
 *   2. TCA9554 GPIO expander
 *   3. AXP2101 PMU (enable display rails, set brightness)
 *   4. SH8601 QSPI reset + init
 *   5. LVGL v9 + display driver
 *   6. FT3168 touch
 *   7. QMI8658 IMU
 *   8. PCF85063 RTC
 *   9. ES8311 codec + PA enable
 *  10. SDMMC SD card
 *
 * Returns ESP_OK on success; ctx is populated with all handles.
 * ============================================================ */
esp_err_t board_hw_init(board_hw_ctx_t *ctx);

/* ============================================================
 * board_hw_set_brightness
 *
 * Adjust display brightness via AXP2101 backlight PWM.
 * value: 0-255
 * ============================================================ */
esp_err_t board_hw_set_brightness(board_hw_ctx_t *ctx, uint8_t value);

/* ============================================================
 * board_hw_get_brightness
 * ============================================================ */
uint8_t board_hw_get_brightness(board_hw_ctx_t *ctx);

/* ============================================================
 * board_hw_pa_enable / board_hw_pa_disable
 *
 * Speaker power amplifier control (GPIO 46).
 * ============================================================ */
esp_err_t board_hw_pa_enable(board_hw_ctx_t *ctx);
esp_err_t board_hw_pa_disable(board_hw_ctx_t *ctx);

/* ============================================================
 * board_hw_get_battery_mv / board_hw_is_charging
 *
 * Battery status from AXP2101 ADC.
 * ============================================================ */
uint32_t board_hw_get_battery_mv(board_hw_ctx_t *ctx);
bool     board_hw_is_charging(board_hw_ctx_t *ctx);

/* ============================================================
 * board_hw_reset_display
 *
 * Toggle display reset line via TCA9554 expander.
 * Can be called independently for display recovery.
 * ============================================================ */
esp_err_t board_hw_reset_display(board_hw_ctx_t *ctx);

#ifdef __cplusplus
}
#endif
