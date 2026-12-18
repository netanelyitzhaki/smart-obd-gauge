#include "board_math.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static bool float_near(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

static void test_lux_to_brightness(void) {
    assert(board_lux_to_brightness_pct(0.0f) == 15U);
    assert(board_lux_to_brightness_pct(5.0f) == 15U);
    assert(board_lux_to_brightness_pct(500.0f) == 100U);
    assert(board_lux_to_brightness_pct(2000.0f) == 100U);

    const uint8_t mid = board_lux_to_brightness_pct(252.5f);
    assert(mid >= 56U && mid <= 59U);
}

static void test_pwm_pnp_inversion(void) {
    /* Active-low 2N3906 PNP: 0% brightness -> 1023 (HIGH/OFF), 100% -> 0 (LOW/ON) */
    assert(board_brightness_to_pwm_duty(0U, 1023U, true) == 1023U);
    assert(board_brightness_to_pwm_duty(100U, 1023U, true) == 0U);
    assert(board_brightness_to_pwm_duty(150U, 1023U, true) == 0U);
    assert(board_brightness_to_pwm_duty(50U, 1023U, true) == 511U);

    /* Active-high check */
    assert(board_brightness_to_pwm_duty(0U, 1023U, false) == 0U);
    assert(board_brightness_to_pwm_duty(100U, 1023U, false) == 1023U);
}

static void test_ema_and_battery_divider(void) {
    assert(float_near(board_ema_filter(0.0f, 12.6f, 0.25f, false), 12.6f, 0.001f));
    assert(float_near(board_ema_filter(12.0f, 14.0f, 0.25f, true), 12.5f, 0.001f));

    /* 100k / 22k divider: 2560 mV on ADC pin -> 2.56 * (122 / 22) = 14.196 V */
    const float batt = board_adc_mv_to_battery_v(2560, 100000.0f, 22000.0f);
    assert(float_near(batt, 14.196f, 0.01f));
    assert(float_near(board_adc_mv_to_battery_v(0, 100000.0f, 22000.0f), 0.0f, 0.001f));
    assert(float_near(board_adc_mv_to_battery_v(1500, 100000.0f, 0.0f), 0.0f, 0.001f));
}

static void test_button_debounce_and_long_press(void) {
    board_btn_fsm_t fsm;
    board_btn_fsm_init(&fsm);

    /* Short glitch (<30ms) ignored */
    assert(board_btn_fsm_update(&fsm, true, 100U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, false, 115U) == BOARD_BTN_NONE);

    /* Valid short press (200ms) fires on release */
    assert(board_btn_fsm_update(&fsm, true, 200U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, true, 240U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, false, 400U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, false, 435U) == BOARD_BTN_SHORT_PRESS);

    /* Valid long press (>=2000ms) fires once while held, nothing on release */
    assert(board_btn_fsm_update(&fsm, true, 1000U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, true, 1035U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, true, 2900U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, true, 3040U) == BOARD_BTN_LONG_PRESS);
    assert(board_btn_fsm_update(&fsm, true, 3500U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, false, 3600U) == BOARD_BTN_NONE);
    assert(board_btn_fsm_update(&fsm, false, 3640U) == BOARD_BTN_NONE);
}

int main(void) {
    test_lux_to_brightness();
    test_pwm_pnp_inversion();
    test_ema_and_battery_divider();
    test_button_debounce_and_long_press();
    printf("[PASS] All board_math PWM, ADC & button FSM tests passed!\n");
    return 0;
}
