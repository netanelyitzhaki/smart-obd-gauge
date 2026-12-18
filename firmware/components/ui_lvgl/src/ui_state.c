#include "ui_state.h"

#include <string.h>

typedef struct {
    const char *code;
    const char *desc;
} dtc_desc_entry_t;

static const dtc_desc_entry_t DTC_TABLE[] = {
    {"P0118", "Coolant Temp Sensor High"},
    {"P0171", "System Too Lean (Bank 1)"},
    {"P0172", "System Too Rich (Bank 1)"},
    {"P0234", "Turbo Overboost Condition"},
    {"P0299", "Turbo Underboost Condition"},
    {"P0300", "Random Misfire Detected"},
    {"P0301", "Cylinder 1 Misfire"},
    {"P0302", "Cylinder 2 Misfire"},
    {"P0303", "Cylinder 3 Misfire"},
    {"P0420", "Catalyst Efficiency Low"},
    {"P0562", "System Voltage Low"},
    {"U0100", "Lost Comm With ECM/PCM"}
};

void ui_state_init(ui_state_t *state) {
    if (state == NULL) {
        return;
    }
    state->active_screen = UI_SCREEN_DRIVING;
    state->clear_state = UI_DTC_CLEAR_IDLE;
    state->theme_mode = UI_THEME_NIGHT;
    ui_state_reset_peaks(state);
}

void ui_state_next_screen(ui_state_t *state) {
    if (state == NULL) {
        return;
    }
    state->active_screen = (ui_screen_t)(((unsigned)state->active_screen + 1U) % (unsigned)UI_SCREEN_COUNT);
    state->clear_state = UI_DTC_CLEAR_IDLE;
}

void ui_state_prev_screen(ui_state_t *state) {
    if (state == NULL) {
        return;
    }
    if (state->active_screen == UI_SCREEN_DRIVING) {
        state->active_screen = (ui_screen_t)(UI_SCREEN_COUNT - 1);
    } else {
        state->active_screen = (ui_screen_t)((unsigned)state->active_screen - 1U);
    }
    state->clear_state = UI_DTC_CLEAR_IDLE;
}

void ui_state_set_theme(ui_state_t *state, ui_theme_mode_t mode) {
    if (state == NULL) {
        return;
    }
    state->theme_mode = (mode == UI_THEME_DAY) ? UI_THEME_DAY : UI_THEME_NIGHT;
}

void ui_state_toggle_theme(ui_state_t *state) {
    if (state == NULL) {
        return;
    }
    state->theme_mode = (state->theme_mode == UI_THEME_NIGHT) ? UI_THEME_DAY : UI_THEME_NIGHT;
}

ui_theme_mode_t ui_state_update_theme_from_lux(ui_state_t *state, float lux) {
    if (state == NULL) {
        return UI_THEME_NIGHT;
    }

    if (lux >= UI_LUX_DAY_THRESHOLD) {
        state->theme_mode = UI_THEME_DAY;
    } else if (lux <= UI_LUX_NIGHT_THRESHOLD) {
        state->theme_mode = UI_THEME_NIGHT;
    }
    return state->theme_mode;
}

void ui_state_reset_peaks(ui_state_t *state) {
    if (state == NULL) {
        return;
    }
    state->peaks.initialized = false;
    state->peaks.max_boost_bar = 0.0f;
    state->peaks.max_coolant_c = 0.0f;
    state->peaks.max_rpm = 0.0f;
}

void ui_state_update_peaks(ui_state_t *state, float boost_bar, float coolant_c, float rpm) {
    if (state == NULL) {
        return;
    }
    if (!state->peaks.initialized) {
        state->peaks.max_boost_bar = boost_bar;
        state->peaks.max_coolant_c = coolant_c;
        state->peaks.max_rpm = rpm;
        state->peaks.initialized = true;
        return;
    }
    if (boost_bar > state->peaks.max_boost_bar) {
        state->peaks.max_boost_bar = boost_bar;
    }
    if (coolant_c > state->peaks.max_coolant_c) {
        state->peaks.max_coolant_c = coolant_c;
    }
    if (rpm > state->peaks.max_rpm) {
        state->peaks.max_rpm = rpm;
    }
}

bool ui_state_on_long_press(ui_state_t *state, size_t active_dtc_count) {
    if (state == NULL) {
        return false;
    }

    if (state->active_screen != UI_SCREEN_DTC_ALERTS || active_dtc_count == 0U) {
        state->clear_state = UI_DTC_CLEAR_IDLE;
        return false;
    }

    if (state->clear_state == UI_DTC_CLEAR_IDLE) {
        state->clear_state = UI_DTC_CLEAR_CONFIRM;
        return false;
    }

    state->clear_state = UI_DTC_CLEAR_IDLE;
    return true;
}

void ui_state_on_short_press(ui_state_t *state) {
    if (state == NULL) {
        return;
    }
    state->clear_state = UI_DTC_CLEAR_IDLE;
}

const char *ui_dtc_lookup_description(const char *code) {
    if (code == NULL || code[0] == '\0') {
        return "Unknown Trouble Code";
    }

    const size_t count = sizeof(DTC_TABLE) / sizeof(DTC_TABLE[0]);
    for (size_t i = 0U; i < count; ++i) {
        if (strcmp(DTC_TABLE[i].code, code) == 0) {
            return DTC_TABLE[i].desc;
        }
    }
    return "Stored Trouble Code";
}