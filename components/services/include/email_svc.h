#pragma once

#include "esp_err.h"

esp_err_t email_svc_init(void);
esp_err_t email_svc_check(int *unread_count);
