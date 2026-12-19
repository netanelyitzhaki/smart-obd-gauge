#include "ui_state.h"

#include <string.h>

typedef struct {
    const char *code;
    const char *desc;
} dtc_desc_entry_t;

static const dtc_desc_entry_t DTC_TABLE[] = {
    /* Air / Fuel Metering & Sensors */
    {"P0100", "MAF Sensor Circuit"},
    {"P0101", "MAF Sensor Range/Perf"},
    {"P0102", "MAF Sensor Input Low"},
    {"P0105", "MAP Sensor Circuit"},
    {"P0106", "MAP Sensor Range/Perf"},
    {"P0107", "MAP Sensor Input Low"},
    {"P0108", "MAP Sensor Input High"},
    {"P0112", "Intake Air Temp Low"},
    {"P0113", "Intake Air Temp High"},
    {"P0115", "Coolant Temp Circuit"},
    {"P0117", "Coolant Temp Sensor Low"},
    {"P0118", "Coolant Temp Sensor High"},
    {"P0120", "Throttle Pos Sensor A"},
    {"P0122", "TPS Sensor Input Low"},
    {"P0123", "TPS Sensor Input High"},
    {"P0128", "Thermostat Temp Below Reg"},
    {"P0130", "O2 Sensor Circuit B1S1"},
    {"P0131", "O2 Sensor Low Volt B1S1"},
    {"P0133", "O2 Sensor Slow Resp B1S1"},
    {"P0134", "O2 Sensor No Activity B1S1"},
    {"P0135", "O2 Heater Circuit B1S1"},
    {"P0141", "O2 Heater Circuit B1S2"},
    {"P0171", "System Too Lean (Bank 1)"},
    {"P0172", "System Too Rich (Bank 1)"},
    {"P0174", "System Too Lean (Bank 2)"},
    {"P0175", "System Too Rich (Bank 2)"},
    /* Injectors & Turbo / Boost */
    {"P0201", "Injector Circuit Cyl 1"},
    {"P0202", "Injector Circuit Cyl 2"},
    {"P0203", "Injector Circuit Cyl 3"},
    {"P0204", "Injector Circuit Cyl 4"},
    {"P0234", "Turbo Overboost Condition"},
    {"P0299", "Turbo Underboost Condition"},
    /* Ignition / Misfire & Coils */
    {"P0300", "Random Misfire Detected"},
    {"P0301", "Cyl 1 Misfire Detected"},
    {"P0302", "Cyl 2 Misfire Detected"},
    {"P0303", "Cyl 3 Misfire Detected"},
    {"P0304", "Cyl 4 Misfire Detected"},
    {"P0305", "Cyl 5 Misfire Detected"},
    {"P0306", "Cyl 6 Misfire Detected"},
    {"P0307", "Cyl 7 Misfire Detected"},
    {"P0308", "Cyl 8 Misfire Detected"},
    {"P0325", "Knock Sensor 1 Circuit"},
    {"P0335", "Crankshaft Pos Sensor A"},
    {"P0340", "Camshaft Pos Sensor A"},
    {"P0351", "Ign Coil A (Cyl 1) Fault"},
    {"P0352", "Ign Coil B (Cyl 2) Fault"},
    {"P0353", "Ign Coil C (Cyl 3) Fault"},
    {"P0354", "Ign Coil D (Cyl 4) Fault"},
    {"P0355", "Ign Coil E (Cyl 5) Fault"},
    {"P0356", "Ign Coil F (Cyl 6) Fault"},
    {"P0357", "Ign Coil G (Cyl 7) Fault"},
    {"P0358", "Ign Coil H (Cyl 8) Fault"},
    /* Emissions, Idle, Charging & CAN */
    {"P0401", "EGR Flow Insufficient"},
    {"P0420", "Catalyst Efficiency Low"},
    {"P0430", "Catalyst Eff Low (Bank 2)"},
    {"P0442", "EVAP Small Leak Detected"},
    {"P0455", "EVAP Gross Leak Detected"},
    {"P0456", "EVAP Very Small Leak"},
    {"P0505", "Idle Air Control Fault"},
    {"P0507", "Idle Control RPM High"},
    {"P0562", "System Voltage Low"},
    {"P0563", "System Voltage High"},
    {"U0100", "Lost Comm With ECM/PCM"},
    {"U0101", "Lost Comm With TCM"},
    {"U0121", "Lost Comm With ABS"}
};

void ui_state_init(ui_state_t *state) {
    if (state == NULL) {
        return;
    }
    state->active_screen = UI_SCREEN_DRIVING;
    state->clear_state = UI_DTC_CLEAR_IDLE;
    state->theme_mode = UI_THEME_NIGHT;
    ui_state_reset_peaks(state);
    ui_misfire_wizard_init(&state->wizard);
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

    /* Subsystem fallback for manufacturer/unlisted SAE J2012 codes */
    if (code[0] == 'P' && code[1] != '\0' && code[2] != '\0') {
        if (code[2] == '3') {
            return "Ignition/Misfire Fault";
        }
        if (code[2] == '1' || code[2] == '2') {
            return "Fuel/Air Metering Fault";
        }
        if (code[2] == '4') {
            return "Emissions System Fault";
        }
    } else if (code[0] == 'U') {
        return "Network/CAN Comm Fault";
    } else if (code[0] == 'C') {
        return "Chassis System Fault";
    } else if (code[0] == 'B') {
        return "Body System Fault";
    }
    return "Stored Trouble Code";
}