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
    assert(strcmp(ui_dtc_lookup_description("P9999"), "Stored Trouble Code") == 0);
    assert(strcmp(ui_dtc_lookup_description(NULL), "Unknown Trouble Code") == 0);
}

int main(void) {
    test_screen_navigation_wrap();
    test_dtc_clear_safeguard();
    test_day_night_theme_hysteresis();
    test_dtc_lookup();
    printf("[PASS] All ui_state navigation, safeguard & day/night tests passed!\n");
    return 0;
}