#ifndef UI_DISPLAY_H
#define UI_DISPLAY_H

#include "esp_err.h"

#include <stdbool.h>
#include <stdint.h>

#define UI_DISP_HRES       320
#define UI_DISP_VRES       240
#define UI_DISP_BUF_LINES  40

typedef struct {
    int mosi_gpio;
    int sclk_gpio;
    int miso_gpio;
    int cs_gpio;
    int dc_gpio;
    int rst_gpio;
    int bl_gpio;
    uint32_t lvgl_task_stack;
    uint32_t lvgl_task_prio;
    int lvgl_task_core;
} ui_display_config_t;

esp_err_t ui_display_init(const ui_display_config_t *cfg);

/* Active-low helper for 2N3906 PNP high-side backlight switch */
void ui_display_set_backlight(bool on);

bool ui_display_lock(uint32_t timeout_ms);
void ui_display_unlock(void);

#endif /* UI_DISPLAY_H */