#pragma once

/*
 * PetPal - Waveshare ESP32-S3-Touch-AMOLED-1.8 (V1) Pin Configuration
 *
 * Hardware: SH8601 display, FT3168 touch, QMI8658 IMU, PCF85063 RTC,
 *           AXP2101 PMU, ES8311 codec, TCA9554 GPIO expander, SDMMC SD
 */

#include "sdkconfig.h"

/* ============================================================
 * I2C Bus (shared by: touch, expander, PMU, IMU, RTC, codec)
 * ============================================================ */
#define IIC_SDA             15
#define IIC_SCL             14
#define IIC_FREQ_HZ         400000

/* ============================================================
 * QSPI Display - SH8601 (368 x 448, little-endian)
 * ============================================================ */
#define LCD_CS              12
#define LCD_SCLK            11
#define LCD_SDIO0           4
#define LCD_SDIO1           5
#define LCD_SDIO2           6
#define LCD_SDIO3           7
#define LCD_WIDTH           368
#define LCD_HEIGHT          448

/* ============================================================
 * Touch - FT3168
 * ============================================================ */
#define TP_INT              21

/* ============================================================
 * I2S Audio - ES8311 Codec
 * ============================================================ */
#define I2S_MCK_IO          16
#define I2S_BCK_IO          9
#define I2S_DI_IO           10
#define I2S_WS_IO           45
#define I2S_DO_IO           8
#define PA_ENABLE_PIN       46

/* I2S standard pin aliases for BSP / codec init */
#define MCLK_PIN            I2S_MCK_IO
#define BCLK_PIN            I2S_BCK_IO
#define WS_PIN              I2S_WS_IO
#define DOUT_PIN            I2S_DO_IO
#define DIN_PIN             I2S_DI_IO

/* ============================================================
 * SD Card - SDMMC (1-bit mode)
 * ============================================================ */
#define SDMMC_CLK            2
#define SDMMC_CMD            1
#define SDMMC_D0             3

/* ============================================================
 * Button Inputs (ADC / PWM keys)
 * ============================================================ */
#define BTN_BOOT_GPIO        0   /* BOOT button - ADC channel */
#define BTN_PWR_GPIO         -1  /* PWR button handled by PMU */

/* ============================================================
 * I2C Device Addresses
 * ============================================================ */
#define AXP2101_I2C_ADDR     0x34
#define PCF85063_I2C_ADDR    0x51
#define QMI8658_I2C_ADDR     0x6B
#define FT3168_I2C_ADDR      0x38
#define ES8311_I2C_ADDR      0x18
#define TCA9554_I2C_ADDR     0x20

/* ============================================================
 * TCA9554 GPIO Expander Pin Mapping
 * ============================================================ */
#define EXPANDER_RST_PIN     6   /* Display reset (active low) */
#define EXPANDER_SD_CS       7   /* SD card CS (SPI mode, if used) */

/* ============================================================
 * Display Backlight via AXP2101
 * ============================================================ */
#define BRIGHTNESS_DEFAULT   128  /* 0-255, always visible at boot */
#define BRIGHTNESS_MIN       10
#define BRIGHTNESS_MAX       255

/* ============================================================
 * Audio Defaults
 * ============================================================ */
#define AUDIO_SAMPLE_RATE    44100
#define AUDIO_I2S_NUM        I2S_NUM_0

/* ============================================================
 * LVGL Display Buffer
 * ============================================================ */
#define LVGL_DRAW_BUFF_STRIDE  LCD_WIDTH
#define LVGL_DRAW_BUFF_HEIGHT  60
