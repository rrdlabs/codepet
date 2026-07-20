#pragma once

#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t email_svc_init(void);
esp_err_t email_svc_check(uint32_t *unread_count);

#ifdef __cplusplus
}
#endif
