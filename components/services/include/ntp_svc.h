#pragma once

#include "esp_err.h"
#include <stdbool.h>

esp_err_t ntp_svc_init(void);
esp_err_t ntp_svc_sync(void);
bool ntp_svc_is_synced(void);
