#include "ui_display.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_ili9341.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lvgl_port.h"

static const char *TAG = "ui_display";
static int s_bl_gpio = -1;

void ui_display_set_backlight(bool on) {
    if (s_bl_gpio < 0) {
        return;
    }
    /* 2N3906 PNP transistor conducts when Base is driven LOW */
    gpio_set_level((gpio_num_t)s_bl_gpio, on ? 0 : 1);
}

esp_err_t ui_display_init(const ui_display_config_t *cfg) {
    ESP_RETURN_ON_FALSE(cfg != NULL, ESP_ERR_INVALID_ARG, TAG, "cfg is NULL");

    /* Backlight GPIO (optional: pass -1 when board_backlight LEDC PWM owns the pin) */
    s_bl_gpio = cfg->bl_gpio;
    if (cfg->bl_gpio >= 0) {
        const gpio_config_t bl_cfg = {
            .pin_bit_mask = (1ULL << (uint32_t)cfg->bl_gpio),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE
        };
        ESP_RETURN_ON_ERROR(gpio_config(&bl_cfg), TAG, "Backlight GPIO init failed");
        ui_display_set_backlight(false);
    }

    const spi_bus_config_t bus_cfg = {
        .sclk_io_num = cfg->sclk_gpio,
        .mosi_io_num = cfg->mosi_gpio,
        .miso_io_num = cfg->miso_gpio,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = UI_DISP_HRES * UI_DISP_BUF_LINES * (int)sizeof(uint16_t)
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH_AUTO),
                        TAG, "SPI2 bus init failed");

    esp_lcd_panel_io_handle_t io_handle = NULL;
    const esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = cfg->dc_gpio,
        .cs_gpio_num = cfg->cs_gpio,
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10
    };
    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_cfg, &io_handle),
        TAG, "LCD SPI IO init failed");

    esp_lcd_panel_handle_t panel_handle = NULL;
    const esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = cfg->rst_gpio,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_ili9341(io_handle, &panel_cfg, &panel_handle),
                        TAG, "ILI9341 panel create failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel_handle), TAG, "Panel reset failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel_handle), TAG, "Panel init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_swap_xy(panel_handle, true), TAG, "Panel swap_xy failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(panel_handle, false, false), TAG, "Panel mirror failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_set_gap(panel_handle, 0, 0), TAG, "Panel set_gap failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel_handle, true), TAG, "Panel on failed");

    lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_cfg.task_priority = cfg->lvgl_task_prio;
    lvgl_cfg.task_stack = cfg->lvgl_task_stack;
    lvgl_cfg.task_affinity = cfg->lvgl_task_core;
    ESP_RETURN_ON_ERROR(lvgl_port_init(&lvgl_cfg), TAG, "LVGL port init failed");

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io_handle,
        .panel_handle = panel_handle,
        .buffer_size = UI_DISP_HRES * UI_DISP_BUF_LINES,
        .double_buffer = true,
        .hres = UI_DISP_HRES,
        .vres = UI_DISP_VRES,
        .monochrome = false,
        .rotation = {
            .swap_xy = true,
            .mirror_x = false,
            .mirror_y = false
        },
        .flags = {
            .buff_dma = true
        }
    };

    lv_disp_t *disp = lvgl_port_add_disp(&disp_cfg);
    ESP_RETURN_ON_FALSE(disp != NULL, ESP_FAIL, TAG, "LVGL add display failed");

    ui_display_set_backlight(true);
    return ESP_OK;
}

bool ui_display_lock(uint32_t timeout_ms) {
    return lvgl_port_lock(timeout_ms);
}

void ui_display_unlock(void) {
    lvgl_port_unlock();
}