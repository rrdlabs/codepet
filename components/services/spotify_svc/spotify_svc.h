#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t spotify_svc_init(void);
esp_err_t spotify_svc_connect(void);

#ifdef __cplusplus
}
#endif
