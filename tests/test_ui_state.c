#include "ui_state.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_screen_navigation_wrap(void) {
    ui_state_t st;
    ui_state_init(&st);
    assert(st.active_screen == UI_SCREEN_DRIVING);
    assert(st.clear_state == UI_DTC_CLEAR_IDLE);

    ui_state_next_screen(&st);
    assert(st.active_screen == UI_SCREEN_DIAGNOSTICS);

    ui_state_next_screen(&st);
    assert(st.active_screen == UI_SCREEN_DTC_ALERTS);

    ui_state_next_screen(&st);
    assert(st.active_screen == UI_SCREEN_DRIVING);

    ui_state_prev_screen(&st);
    assert(st.active_screen == UI_SCREEN_DTC_ALERTS);
}

static void test_dtc_clear_safeguard(void) {
    ui_state_t st;
    ui_state_init(&st);

    /* Ignored on Driving screen */
    assert(ui_state_on_long_press(&st, 2U) == false);
    assert(st.clear_state == UI_DTC_CLEAR_IDLE);

    /* Move to DTC screen */
    ui_state_prev_screen(&st);
    assert(st.active_screen == UI_SCREEN_DTC_ALERTS);

    /* Ignored if 0 DTCs active */
    assert(ui_state_on_long_press(&st, 0U) == false);
    assert(st.clear_state == UI_DTC_CLEAR_IDLE);

    /* 1st long press enters confirmation, short press cancels */
    assert(ui_state_on_long_press(&st, 2U) == false);
    assert(st.clear_state == UI_DTC_CLEAR_CONFIRM);
    ui_state_on_short_press(&st);
    assert(st.clear_state == UI_DTC_CLEAR_IDLE);

    /* 1st long press -> confirm, 2nd long press -> executes clear */
    assert(ui_state_on_long_press(&st, 2U) == false);
    assert(st.clear_state == UI_DTC_CLEAR_CONFIRM);
    assert(ui_state_on_long_press(&st, 2U) == true);
    assert(st.clear_state == UI_DTC_CLEAR_IDLE);

    /* Navigating away cancels pending confirmation */
    assert(ui_state_on_long_press(&st, 1U) == false);
    assert(st.clear_state == UI_DTC_CLEAR_CONFIRM);
    ui_state_next_screen(&st);
    assert(st.clear_state == UI_DTC_CLEAR_IDLE);
}

static void test_day_night_theme_hysteresis(void) {
    ui_state_t st;
    ui_state_init(&st);
    assert(st.theme_mode == UI_THEME_NIGHT);

    /* Mid-range lux keeps current Night mode (no flicker) */
    assert(ui_state_update_theme_from_lux(&st, 180.0f) == UI_THEME_NIGHT);

    /* Bright sunlight switches to Day mode */
    assert(ui_state_update_theme_from_lux(&st, 300.0f) == UI_THEME_DAY);

    /* Mid-range lux keeps current Day mode */
    assert(ui_state_update_theme_from_lux(&st, 180.0f) == UI_THEME_DAY);

    /* Darkness switches back to Night mode */
    assert(ui_state_update_theme_from_lux(&st, 80.0f) == UI_THEME_NIGHT);

    /* Manual toggle works cleanly */
    ui_state_toggle_theme(&st);
    assert(st.theme_mode == UI_THEME_DAY);
}

static void test_dtc_lookup(void) {
    assert(strcmp(ui_dtc_lookup_description("P0171"), "System Too Lean (Bank 1)") == 0);
    assert(strcmp(ui_dtc_lookup_description("P0300"), "Random Misfire Detected") == 0);
    assert(strcmp(ui_dtc_lookup_description("P0304"), "Cyl 4 Misfire Detected") == 0);
    assert(strcmp(ui_dtc_lookup_description("P0352"), "Ign Coil B (Cyl 2) Fault") == 0);
    assert(strcmp(ui_dtc_lookup_description("P0399"), "Ignition/Misfire Fault") == 0);
    assert(strcmp(ui_dtc_lookup_description("U0199"), "Network/CAN Comm Fault") == 0);
    assert(strcmp(ui_dtc_lookup_description("P9999"), "Stored Trouble Code") == 0);
    assert(strcmp(ui_dtc_lookup_description(NULL), "Unknown Trouble Code") == 0);
}

static void test_peak_hold_tracking_and_reset(void) {
    ui_state_t st;
    ui_state_init(&st);
    assert(st.peaks.initialized == false);

    /* First sample initializes peaks (including negative boost/vacuum) */
    ui_state_update_peaks(&st, -0.4f, 82.0f, 1200.0f);
    assert(st.peaks.initialized == true);
    assert(st.peaks.max_boost_bar > -0.41f && st.peaks.max_boost_bar < -0.39f);
    assert(st.peaks.max_coolant_c > 81.9f && st.peaks.max_coolant_c < 82.1f);
    assert(st.peaks.max_rpm > 1199.0f && st.peaks.max_rpm < 1201.0f);

    /* Higher values update peaks; lower values do not overwrite */
    ui_state_update_peaks(&st, 1.25f, 94.0f, 5400.0f);
    ui_state_update_peaks(&st, 0.30f, 88.0f, 2100.0f);
    assert(st.peaks.max_boost_bar > 1.24f && st.peaks.max_boost_bar < 1.26f);
    assert(st.peaks.max_coolant_c > 93.9f && st.peaks.max_coolant_c < 94.1f);
    assert(st.peaks.max_rpm > 5399.0f && st.peaks.max_rpm < 5401.0f);

    /* Reset clears peaks cleanly */
    ui_state_reset_peaks(&st);
    assert(st.peaks.initialized == false);
    assert(st.peaks.max_rpm == 0.0f);
}

int main(void) {
    test_screen_navigation_wrap();
    test_dtc_clear_safeguard();
    test_day_night_theme_hysteresis();
    test_dtc_lookup();
    test_peak_hold_tracking_and_reset();
    printf("[PASS] All ui_state navigation, safeguard, peak-hold & day/night tests passed!\n");
    return 0;
}