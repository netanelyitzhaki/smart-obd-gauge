#ifndef UI_STATE_H
#define UI_STATE_H

#include "ui_misfire_wizard.h"

#include <stdbool.h>
#include <stddef.h>

#define UI_LUX_DAY_THRESHOLD    250.0f
#define UI_LUX_NIGHT_THRESHOLD  120.0f

typedef enum {
    UI_SCREEN_DRIVING = 0,
    UI_SCREEN_DIAGNOSTICS,
    UI_SCREEN_DTC_ALERTS,
    UI_SCREEN_COUNT
} ui_screen_t;

typedef enum {
    UI_DTC_CLEAR_IDLE = 0,
    UI_DTC_CLEAR_CONFIRM
} ui_dtc_clear_state_t;

typedef enum {
    UI_THEME_NIGHT = 0,
    UI_THEME_DAY
} ui_theme_mode_t;

typedef struct {
    bool initialized;
    float max_boost_bar;
    float max_coolant_c;
    float max_rpm;
} ui_peak_hold_t;

typedef struct {
    ui_screen_t active_screen;
    ui_dtc_clear_state_t clear_state;
    ui_theme_mode_t theme_mode;
    ui_peak_hold_t peaks;
    ui_misfire_wizard_t wizard;
} ui_state_t;

void ui_state_init(ui_state_t *state);

void ui_state_next_screen(ui_state_t *state);
void ui_state_prev_screen(ui_state_t *state);

void ui_state_set_theme(ui_state_t *state, ui_theme_mode_t mode);
void ui_state_toggle_theme(ui_state_t *state);
ui_theme_mode_t ui_state_update_theme_from_lux(ui_state_t *state, float lux);

void ui_state_reset_peaks(ui_state_t *state);
void ui_state_update_peaks(ui_state_t *state, float boost_bar, float coolant_c, float rpm);

bool ui_state_on_long_press(ui_state_t *state, size_t active_dtc_count);
void ui_state_on_short_press(ui_state_t *state);

const char *ui_dtc_lookup_description(const char *code);

#endif /* UI_STATE_H */