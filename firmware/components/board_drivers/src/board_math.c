#include "board_math.h"

#include <stddef.h>

uint8_t board_lux_to_brightness_pct(float lux) {
    const float min_lux = 5.0f;
    const float max_lux = 500.0f;
    const float min_pct = 15.0f;
    const float max_pct = 100.0f;

    if (lux <= min_lux) {
        return (uint8_t)min_pct;
    }
    if (lux >= max_lux) {
        return (uint8_t)max_pct;
    }

    const float ratio = (lux - min_lux) / (max_lux - min_lux);
    const float pct = min_pct + (ratio * (max_pct - min_pct));
    return (uint8_t)(pct + 0.5f);
}

uint32_t board_brightness_to_pwm_duty(uint8_t pct, uint32_t max_duty, bool active_low) {
    if (pct > 100U) {
        pct = 100U;
    }

    const uint32_t on_duty = ((uint32_t)pct * max_duty + 50U) / 100U;
    return active_low ? (max_duty - on_duty) : on_duty;
}

float board_ema_filter(float prev, float sample, float alpha, bool initialized) {
    if (!initialized) {
        return sample;
    }
    if (alpha < 0.0f) {
        alpha = 0.0f;
    } else if (alpha > 1.0f) {
        alpha = 1.0f;
    }
    return prev + (alpha * (sample - prev));
}

float board_adc_mv_to_battery_v(int adc_mv, float r_top_ohm, float r_bot_ohm) {
    if (adc_mv <= 0 || r_bot_ohm <= 0.0f || r_top_ohm < 0.0f) {
        return 0.0f;
    }
    const float pin_v = (float)adc_mv / 1000.0f;
    return pin_v * ((r_top_ohm + r_bot_ohm) / r_bot_ohm);
}

void board_btn_fsm_init(board_btn_fsm_t *fsm) {
    if (fsm == NULL) {
        return;
    }
    fsm->raw_state = false;
    fsm->stable_state = false;
    fsm->long_fired = false;
    fsm->last_change_ms = 0U;
    fsm->press_start_ms = 0U;
}

board_btn_event_t board_btn_fsm_update(board_btn_fsm_t *fsm, bool pressed, uint32_t now_ms) {
    if (fsm == NULL) {
        return BOARD_BTN_NONE;
    }

    if (pressed != fsm->raw_state) {
        fsm->raw_state = pressed;
        fsm->last_change_ms = now_ms;
    }

    if ((now_ms - fsm->last_change_ms) >= BOARD_BTN_DEBOUNCE_MS) {
        if (fsm->stable_state != fsm->raw_state) {
            fsm->stable_state = fsm->raw_state;
            if (fsm->stable_state) {
                fsm->press_start_ms = now_ms;
                fsm->long_fired = false;
            } else if (!fsm->long_fired) {
                return BOARD_BTN_SHORT_PRESS;
            }
        }
    }

    if (fsm->stable_state && !fsm->long_fired) {
        if ((now_ms - fsm->press_start_ms) >= BOARD_BTN_LONG_PRESS_MS) {
            fsm->long_fired = true;
            return BOARD_BTN_LONG_PRESS;
        }
    }

    return BOARD_BTN_NONE;
}
