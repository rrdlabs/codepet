#include "img_decoder.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "jpeg_decoder.h"
#include "lvgl.h"
#include <string.h>

static const char *TAG = "img_decoder";

esp_err_t img_decoder_init(void)
{
    ESP_LOGI(TAG, "Image decoder initialized (esp_jpeg)");
    return ESP_OK;
}

lv_obj_t *img_decoder_decode(lv_obj_t *parent, const uint8_t *data, size_t len)
{
    if (!parent || !data || len == 0) {
        return NULL;
    }

    uint32_t out_buf_size = 368 * 448 * 2;
    uint8_t *out_buf = heap_caps_malloc(out_buf_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!out_buf) {
        ESP_LOGE(TAG, "Failed to allocate output buffer (%u bytes)", (unsigned)out_buf_size);
        return NULL;
    }

    esp_jpeg_image_cfg_t jpeg_cfg = {
        .indata = (uint8_t *)data,
        .indata_size = (uint32_t)len,
        .outbuf = out_buf,
        .outbuf_size = out_buf_size,
        .out_format = JPEG_IMAGE_FORMAT_RGB565,
        .out_scale = JPEG_IMAGE_SCALE_0,
        .flags.swap_color_bytes = 1,
    };

    esp_jpeg_image_output_t img_info = {0};
    esp_err_t ret = esp_jpeg_decode(&jpeg_cfg, &img_info);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "JPEG decode failed: %s", esp_err_to_name(ret));
        heap_caps_free(out_buf);
        return NULL;
    }

    ESP_LOGI(TAG, "Decoded JPEG %dx%d", img_info.width, img_info.height);

    lv_image_dsc_t *img_dsc = heap_caps_malloc(sizeof(lv_image_dsc_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!img_dsc) {
        heap_caps_free(out_buf);
        return NULL;
    }

    memset(img_dsc, 0, sizeof(*img_dsc));
    img_dsc->header.magic = LV_IMAGE_HEADER_MAGIC;
    img_dsc->header.cf = LV_COLOR_FORMAT_RGB565;
    img_dsc->header.w = img_info.width;
    img_dsc->header.h = img_info.height;
    img_dsc->header.stride = img_info.width * 2;
    img_dsc->data_size = img_info.width * img_info.height * 2;
    img_dsc->data = out_buf;

    lv_obj_t *img = lv_image_create(parent);
    lv_image_set_src(img, img_dsc);

    ESP_LOGI(TAG, "Created LVGL image %dx%d", img_info.width, img_info.height);
    return img;
}
