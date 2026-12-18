#ifndef BOARD_DRIVERS_H
#define BOARD_DRIVERS_H

#include "esp_err.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BOARD_INPUT_NONE = 0,
    BOARD_INPUT_CW,
    BOARD_INPUT_CCW,
    BOARD_INPUT_SHORT_PRESS,
    BOARD_INPUT_LONG_PRESS
} board_input_event_t;

/* KY-040 Rotary Encoder */
esp_err_t board_encoder_init(int clk_gpio, int dt_gpio, int sw_gpio);
board_input_event_t board_encoder_poll(void);

/* BH1750 Ambient Light Sensor (I2C) + 2N3906 PNP Backlight PWM (LEDC) */
esp_err_t board_backlight_init(int bl_gpio, int sda_gpio, int scl_gpio);
void board_backlight_set_percent(uint8_t pct);
void board_backlight_set_enabled(bool enabled);
bool board_backlight_read_lux(float *out_lux);

/* Vehicle Battery Voltage Divider (ADC1) */
esp_err_t board_batt_adc_init(int adc_gpio, float r_top_ohm, float r_bot_ohm);
bool board_batt_adc_read_v(float *out_volts);

#endif /* BOARD_DRIVERS_H */
