#ifndef BOARD_MATH_H
#define BOARD_MATH_H

#include <stdbool.h>
#include <stdint.h>

#define BOARD_BTN_DEBOUNCE_MS    30U
#define BOARD_BTN_LONG_PRESS_MS  2000U

typedef enum {
    BOARD_BTN_NONE = 0,
    BOARD_BTN_SHORT_PRESS,
    BOARD_BTN_LONG_PRESS
} board_btn_event_t;

typedef struct {
    bool raw_state;
    bool stable_state;
    bool long_fired;
    uint32_t last_change_ms;
    uint32_t press_start_ms;
} board_btn_fsm_t;

/* Maps ambient light (Lux) to 15%..100% display brightness */
uint8_t board_lux_to_brightness_pct(float lux);

/* Converts 0..100% brightness to PWM duty (inverted when active_low=true for 2N3906 PNP) */
uint32_t board_brightness_to_pwm_duty(uint8_t pct, uint32_t max_duty, bool active_low);

/* Exponential Moving Average smoothing filter */
float board_ema_filter(float prev, float sample, float alpha, bool initialized);

/* Converts ADC millivolts through R_top / R_bot divider into vehicle battery Volts */
float board_adc_mv_to_battery_v(int adc_mv, float r_top_ohm, float r_bot_ohm);

void board_btn_fsm_init(board_btn_fsm_t *fsm);
board_btn_event_t board_btn_fsm_update(board_btn_fsm_t *fsm, bool pressed, uint32_t now_ms);

#endif /* BOARD_MATH_H */
