/*
 * board_hw.c - Waveshare ESP32-S3-Touch-AMOLED-1.8 (V1) Hardware Init
 */

#include "board_hw.h"
#include "pin_config.h"

#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_check.h"

/* I2C */
#include "driver/i2c_master.h"

/* BSP - I2C, audio, SD */
#include "bsp/esp32_s3_touch_amoled_1_8.h"

/* SH8601 QSPI display */
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_sh8601.h"
#include "driver/spi_master.h"

/* LVGL port */
#include "lvgl.h"
#include "esp_lvgl_port.h"

/* Touch - FT5x06 (compatible with FT3168) */
#include "esp_lcd_touch.h"
#include "esp_lcd_touch_ft5x06.h"
#include "esp_lcd_io_i2c.h"

/* TCA9554 IO Expander */
#include "esp_io_expander_tca9554.h"
#include "esp_io_expander.h"

/* GPIO */
#include "driver/gpio.h"

/* Heap */
#include "esp_heap_caps.h"

static const char *TAG = "board_hw";

/* ---- Internal state ---- */
static esp_io_expander_handle_t s_expander = NULL;
static i2c_master_bus_handle_t  s_i2c_bus  = NULL;
static uint8_t                  s_brightness = BRIGHTNESS_DEFAULT;

/* AXP2101 I2C helper */
static i2c_master_dev_handle_t  s_pmu_dev = NULL;
static i2c_master_dev_handle_t  s_imu_dev = NULL;
static i2c_master_dev_handle_t  s_rtc_dev = NULL;

/* ============================================================
 * Low-level I2C register read/write helpers
 * ============================================================ */
static esp_err_t i2c_reg_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t val)
{
    return i2c_master_transmit(dev, &val, 1, 100);
}

static esp_err_t i2c_reg_read(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *val, size_t len)
{
    return i2c_master_transmit_receive(dev, &reg, 1, val, len, 100);
}

/* ============================================================
 * AXP2101 PMU helpers
 * ============================================================ */
static esp_err_t axp2101_write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(s_pmu_dev, buf, 2, 100);
}

static uint8_t axp2101_read_reg(uint8_t reg)
{
    uint8_t val = 0;
    i2c_reg_read(s_pmu_dev, reg, &val, 1);
    return val;
}

static esp_err_t pmu_init_device(i2c_master_bus_handle_t bus)
{
    ESP_LOGI(TAG, "Init AXP2101 PMU");

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = AXP2101_I2C_ADDR,
        .scl_speed_hz = IIC_FREQ_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &dev_cfg, &s_pmu_dev),
                        TAG, "AXP2101 I2C add failed");

    /* Verify chip ID */
    uint8_t chip_id = axp2101_read_reg(0x03);
    ESP_LOGI(TAG, "AXP2101 chip ID: 0x%02X", chip_id);

    /* Enable DC-DC3 for core/PSRAM (3.3V) */
    axp2101_write_reg(0x27, 0x18);
    vTaskDelay(pdMS_TO_TICKS(10));

    /* Enable ALDO1 (3.3V) - display IO power */
    axp2101_write_reg(0x92, 0x08);
    vTaskDelay(pdMS_TO_TICKS(5));

    /* Enable ALDO2 (1.8V) - display core power */
    axp2101_write_reg(0x93, 0x00);
    vTaskDelay(pdMS_TO_TICKS(5));

    /* Enable BLDO1 (3.3V) - bus power */
    axp2101_write_reg(0x96, 0x08);
    vTaskDelay(pdMS_TO_TICKS(5));

    /* Power enable register: enable DC-DC3, ALDO1, ALDO2, BLDO1 */
    axp2101_write_reg(0x12, 0xFF);
    vTaskDelay(pdMS_TO_TICKS(5));

    /* Enable battery charging at 500mA */
    axp2101_write_reg(0x33, 0xC0);
    axp2101_write_reg(0x36, 0x00);

    /* Set backlight */
    axp2101_write_reg(0x99, BRIGHTNESS_DEFAULT);

    ESP_LOGI(TAG, "AXP2101 PMU OK");
    return ESP_OK;
}

/* ============================================================
 * TCA9554 GPIO Expander Init
 * ============================================================ */
static esp_err_t expander_init(i2c_master_bus_handle_t bus)
{
    ESP_LOGI(TAG, "Init TCA9554 GPIO expander");

    ESP_RETURN_ON_ERROR(esp_io_expander_new_i2c_tca9554(bus, TCA9554_I2C_ADDR, &s_expander),
                        TAG, "TCA9554 probe failed");

    ESP_RETURN_ON_ERROR(esp_io_expander_set_dir(s_expander, EXPANDER_RST_PIN, IO_EXPANDER_OUTPUT),
                        TAG, "Set RST pin direction failed");

    ESP_RETURN_ON_ERROR(esp_io_expander_set_dir(s_expander, EXPANDER_SD_CS, IO_EXPANDER_OUTPUT),
                        TAG, "Set SD CS pin direction failed");

    ESP_RETURN_ON_ERROR(esp_io_expander_set_level(s_expander, EXPANDER_SD_CS, 1),
                        TAG, "Set SD CS high failed");

    ESP_LOGI(TAG, "TCA9554 expander OK");
    return ESP_OK;
}

/* ============================================================
 * Display Reset via TCA9554
 * ============================================================ */
esp_err_t board_hw_reset_display(board_hw_ctx_t *ctx)
{
    ESP_LOGI(TAG, "Display reset via expander");

    esp_io_expander_set_level(s_expander, EXPANDER_RST_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    esp_io_expander_set_level(s_expander, EXPANDER_RST_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(120));

    return ESP_OK;
}

/* ============================================================
 * SH8601 QSPI Display Init
 * ============================================================ */
static esp_err_t display_init(board_hw_ctx_t *ctx)
{
    ESP_LOGI(TAG, "Init SH8601 QSPI display (368x448, LE)");

    /* Initialize QSPI bus */
    spi_bus_config_t bus_cfg = SH8601_PANEL_BUS_QSPI_CONFIG(
        LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3,
        LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t)
    );
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH_AUTO),
                        TAG, "QSPI bus init failed");

    /* Create panel IO using QSPI config macro */
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = SH8601_PANEL_IO_QSPI_CONFIG(LCD_CS, NULL, NULL);
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io_handle),
                        TAG, "QSPI panel IO create failed");
    ctx->panel_io = io_handle;

    /* Create SH8601 panel with QSPI vendor config */
    sh8601_vendor_config_t vendor_config = {
        .flags.use_qspi_interface = 1,
    };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = -1,  /* Reset done via TCA9554 */
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config = &vendor_config,
    };

    esp_lcd_panel_handle_t panel_handle = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_sh8601(io_handle, &panel_config, &panel_handle),
                        TAG, "SH8601 panel create failed");

    esp_lcd_panel_init(panel_handle);
    esp_lcd_panel_disp_on_off(panel_handle, true);

    ctx->panel = panel_handle;

    ESP_LOGI(TAG, "SH8601 display OK");
    return ESP_OK;
}

/* ============================================================
 * LVGL + Touch Init via esp_lvgl_port
 * ============================================================ */
static esp_err_t lvgl_init_with_touch(board_hw_ctx_t *ctx)
{
    ESP_LOGI(TAG, "Init LVGL v9 via esp_lvgl_port");

    const lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_RETURN_ON_ERROR(lvgl_port_init(&lvgl_cfg), TAG, "LVGL port init failed");

    /* Create draw buffer in PSRAM */
    size_t buf_size = LCD_WIDTH * 48 * sizeof(lv_color_t);
    void *buf1 = heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf1) {
        ESP_LOGE(TAG, "LVGL draw buffer alloc failed");
        return ESP_ERR_NO_MEM;
    }

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = ctx->panel_io,
        .panel_handle = ctx->panel,
        .buffer_size = buf_size / sizeof(lv_color_t),
        .hres = LCD_WIDTH,
        .vres = LCD_HEIGHT,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = { .swap_xy = false, .mirror_x = false, .mirror_y = false },
        .flags = {
            .buff_dma = false,
            .buff_spiram = true,
            .swap_bytes = true,
        },
    };

    ctx->lv_display = lvgl_port_add_disp_rgb(&disp_cfg, NULL);
    if (!ctx->lv_display) {
        ESP_LOGE(TAG, "LVGL display add failed");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "LVGL display registered");

    /* Create I2C panel IO for touch */
    esp_lcd_panel_io_handle_t tp_io_handle = NULL;
    esp_lcd_panel_io_i2c_config_t tp_io_config = ESP_LCD_TOUCH_IO_I2C_FT5x06_CONFIG();
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_i2c_bus, &tp_io_config, &tp_io_handle),
                        TAG, "Touch I2C IO create failed");

    /* Init touch - FT5x06 (compatible with FT3168 on V1) */
    esp_lcd_touch_handle_t touch_handle = NULL;
    const esp_lcd_touch_config_t touch_cfg = {
        .x_max = LCD_WIDTH,
        .y_max = LCD_HEIGHT,
        .rst_gpio_num = -1,
        .int_gpio_num = TP_INT,
        .levels = {
            .reset = 0,
            .interrupt = 0,
        },
        .flags = {
            .swap_xy = 0,
            .mirror_x = 0,
            .mirror_y = 0,
        },
    };

    ESP_RETURN_ON_ERROR(esp_lcd_touch_new_i2c_ft5x06(tp_io_handle, &touch_cfg, &touch_handle),
                        TAG, "FT5x06 touch init failed");

    /* Register touch as LVGL input device */
    const lvgl_port_touch_cfg_t touch_input_cfg = {
        .disp = ctx->lv_display,
        .handle = touch_handle,
    };
    lv_indev_t *indev = lvgl_port_add_touch(&touch_input_cfg);
    ctx->touch_indev = indev;

    ESP_LOGI(TAG, "Touch registered with LVGL");
    return ESP_OK;
}

/* ============================================================
 * QMI8658 IMU Init (direct I2C registers)
 * ============================================================ */
static esp_err_t imu_init(i2c_master_bus_handle_t bus)
{
    ESP_LOGI(TAG, "Init QMI8658 IMU");

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = QMI8658_I2C_ADDR,
        .scl_speed_hz = IIC_FREQ_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &dev_cfg, &s_imu_dev),
                        TAG, "QMI8658 I2C add failed");

    uint8_t chip_id = 0;
    ESP_RETURN_ON_ERROR(i2c_reg_read(s_imu_dev, 0x00, &chip_id, 1),
                        TAG, "QMI8658 read chip ID failed");
    ESP_LOGI(TAG, "QMI8658 chip ID: 0x%02X", chip_id);

    if (chip_id != 0x05) {
        ESP_LOGE(TAG, "Unexpected QMI8658 chip ID");
        return ESP_FAIL;
    }

    i2c_reg_write(s_imu_dev, 0x02, 0x60);
    i2c_reg_write(s_imu_dev, 0x06, 0x00);
    i2c_reg_write(s_imu_dev, 0x08, 0x01);
    i2c_reg_write(s_imu_dev, 0x09, 0x01);
    i2c_reg_write(s_imu_dev, 0x0A, 0x00);
    i2c_reg_write(s_imu_dev, 0x07, 0x03);

    ESP_LOGI(TAG, "QMI8658 IMU OK");
    return ESP_OK;
}

/* ============================================================
 * PCF85063 RTC Init (direct I2C registers)
 * ============================================================ */
static esp_err_t rtc_init(i2c_master_bus_handle_t bus)
{
    ESP_LOGI(TAG, "Init PCF85063 RTC");

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = PCF85063_I2C_ADDR,
        .scl_speed_hz = IIC_FREQ_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &dev_cfg, &s_rtc_dev),
                        TAG, "PCF85063 I2C add failed");

    uint8_t ctrl = 0;
    ESP_RETURN_ON_ERROR(i2c_reg_read(s_rtc_dev, 0x00, &ctrl, 1),
                        TAG, "PCF85063 read failed");

    ESP_LOGI(TAG, "PCF85063 RTC OK (ctrl: 0x%02X)", ctrl);
    return ESP_OK;
}

/* ============================================================
 * Brightness Control
 * ============================================================ */
esp_err_t board_hw_set_brightness(board_hw_ctx_t *ctx, uint8_t value)
{
    s_brightness = value;
    if (s_pmu_dev) {
        axp2101_write_reg(0x99, value);
    }
    return ESP_OK;
}

uint8_t board_hw_get_brightness(board_hw_ctx_t *ctx)
{
    return s_brightness;
}

/* ============================================================
 * PA Enable (GPIO 46)
 * ============================================================ */
esp_err_t board_hw_pa_enable(board_hw_ctx_t *ctx)
{
    ESP_LOGI(TAG, "Enable speaker PA");
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PA_ENABLE_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(PA_ENABLE_PIN, 1);
    return ESP_OK;
}

esp_err_t board_hw_pa_disable(board_hw_ctx_t *ctx)
{
    gpio_set_level(PA_ENABLE_PIN, 0);
    return ESP_OK;
}

/* ============================================================
 * Battery Status from AXP2101
 * ============================================================ */
uint32_t board_hw_get_battery_mv(board_hw_ctx_t *ctx)
{
    if (!s_pmu_dev) return 0;

    uint8_t raw[2] = {0};
    i2c_reg_read(s_pmu_dev, 0x78, raw, 2);
    uint32_t voltage = ((raw[0] << 4) | (raw[1] & 0x0F)) * 11 / 10;
    return voltage;
}

bool board_hw_is_charging(board_hw_ctx_t *ctx)
{
    if (!s_pmu_dev) return false;

    uint8_t status = axp2101_read_reg(0x01);
    return (status & 0x40) != 0;
}

/* ============================================================
 * board_hw_init - Full Hardware Bring-Up
 * ============================================================ */
esp_err_t board_hw_init(board_hw_ctx_t *ctx)
{
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "  PetPal Hardware Init");
    ESP_LOGI(TAG, "  Board: ESP32-S3-Touch-AMOLED-1.8 V1");
    ESP_LOGI(TAG, "========================================");

    memset(ctx, 0, sizeof(*ctx));

    ESP_LOGI(TAG, "[1/11] Init I2C bus");
    ESP_RETURN_ON_ERROR(bsp_i2c_init(), TAG, "I2C init failed");
    s_i2c_bus = bsp_i2c_get_handle();

    ESP_LOGI(TAG, "[2/11] Init TCA9554 GPIO expander");
    ESP_RETURN_ON_ERROR(expander_init(s_i2c_bus), TAG, "Expander init failed");

    ESP_LOGI(TAG, "[3/11] Init AXP2101 PMU");
    ESP_RETURN_ON_ERROR(pmu_init_device(s_i2c_bus), TAG, "PMU init failed");

    ESP_LOGI(TAG, "[4/11] Reset display via expander");
    ESP_RETURN_ON_ERROR(board_hw_reset_display(ctx), TAG, "Display reset failed");

    ESP_LOGI(TAG, "[5/11] Init SH8601 QSPI display");
    ESP_RETURN_ON_ERROR(display_init(ctx), TAG, "Display init failed");

    ESP_LOGI(TAG, "[6/11] Init LVGL v9 + touch");
    ESP_RETURN_ON_ERROR(lvgl_init_with_touch(ctx), TAG, "LVGL init failed");

    ESP_LOGI(TAG, "[7/11] Init QMI8658 IMU");
    ESP_RETURN_ON_ERROR(imu_init(s_i2c_bus), TAG, "IMU init failed");

    ESP_LOGI(TAG, "[8/11] Init PCF85063 RTC");
    ESP_RETURN_ON_ERROR(rtc_init(s_i2c_bus), TAG, "RTC init failed");

    ESP_LOGI(TAG, "[9/11] Init ES8311 audio codec");
    ctx->audio_handle = bsp_audio_codec_speaker_init();
    ESP_RETURN_ON_FALSE(ctx->audio_handle != NULL, ESP_FAIL, TAG, "Audio init failed");

    ESP_LOGI(TAG, "[10/11] Enable speaker PA");
    ESP_RETURN_ON_ERROR(board_hw_pa_enable(ctx), TAG, "PA enable failed");

    ESP_LOGI(TAG, "[11/11] Mount SD card");
    esp_err_t sd_ret = bsp_sdcard_mount();
    ctx->sd_mounted = (sd_ret == ESP_OK);
    if (!ctx->sd_mounted) {
        ESP_LOGW(TAG, "SD card not mounted (may not be present)");
    }

    board_hw_set_brightness(ctx, BRIGHTNESS_DEFAULT);
    ctx->ready = true;

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "  Hardware init COMPLETE");
    ESP_LOGI(TAG, "  Battery: %"PRIu32" mV, Charging: %s",
             board_hw_get_battery_mv(ctx),
             board_hw_is_charging(ctx) ? "YES" : "NO");
    ESP_LOGI(TAG, "========================================");

    return ESP_OK;
}
