#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Boot animation - draws on LVGL screen, blocks until complete */
void boot_anim_run(lv_display_t *disp);

#ifdef __cplusplus
}
#endif
