#include "ui_misfire_wizard.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void add_stored_dtc(obd_telemetry_snapshot_t *snap, const char *code) {
    assert(snap->dtc_count < OBD_TELEMETRY_MAX_DTCS);
    (void)strncpy(snap->dtcs[snap->dtc_count].code, code, OBD_DTC_STR_LEN - 1U);
    snap->dtcs[snap->dtc_count].code[OBD_DTC_STR_LEN - 1U] = '\0';
    snap->dtc_count++;
}

static void add_pending_dtc(obd_telemetry_snapshot_t *snap, const char *code) {
    assert(snap->pending_dtc_count < OBD_TELEMETRY_MAX_DTCS);
    (void)strncpy(snap->pending_dtcs[snap->pending_dtc_count].code, code, OBD_DTC_STR_LEN - 1U);
    snap->pending_dtcs[snap->pending_dtc_count].code[OBD_DTC_STR_LEN - 1U] = '\0';
    snap->pending_dtc_count++;
}

static void test_no_misfire_and_exit(void) {
    ui_misfire_wizard_t wiz;
    obd_telemetry_snapshot_t snap;
    (void)memset(&snap, 0, sizeof(snap));
    add_stored_dtc(&snap, "P0171");

    ui_misfire_wizard_init(&wiz);
    assert(ui_misfire_wizard_is_active(&wiz) == false);

    assert(ui_misfire_wizard_start(&wiz, &snap) == UI_WIZ_ACT_REFRESH_DTCS);
    assert(ui_misfire_wizard_is_active(&wiz) == true);
    assert(wiz.step == UI_WIZ_RESULT);
    assert(wiz.verdict == UI_WIZ_VERDICT_NO_MISFIRE);

    assert(ui_misfire_wizard_exit(&wiz) == UI_WIZ_ACT_EXIT);
    assert(ui_misfire_wizard_is_active(&wiz) == false);
}

static void test_coil_circuit_immediate_verdict(void) {
    ui_misfire_wizard_t wiz;
    obd_telemetry_snapshot_t snap;
    (void)memset(&snap, 0, sizeof(snap));
    add_pending_dtc(&snap, "P0352");
    add_pending_dtc(&snap, "P0302");

    /* P035x takes priority over P030x and jumps directly to verdict */
    assert(ui_misfire_wizard_start(&wiz, &snap) == UI_WIZ_ACT_REFRESH_DTCS);
    assert(wiz.step == UI_WIZ_RESULT);
    assert(wiz.verdict == UI_WIZ_VERDICT_COIL_CIRCUIT);
    assert(wiz.target_cyl == 2U);
    assert(strcmp(wiz.trigger_code, "P0352") == 0);
}

static void test_random_misfire_p0300(void) {
    ui_misfire_wizard_t wiz;
    obd_telemetry_snapshot_t snap;
    (void)memset(&snap, 0, sizeof(snap));
    add_stored_dtc(&snap, "P0300");

    assert(ui_misfire_wizard_start(&wiz, &snap) == UI_WIZ_ACT_REFRESH_DTCS);
    assert(wiz.step == UI_WIZ_RESULT);
    assert(wiz.verdict == UI_WIZ_VERDICT_RANDOM_MISFIRE);
    assert(strcmp(wiz.trigger_code, "P0300") == 0);
}

static void test_coil_swap_detects_faulty_coil(void) {
    ui_misfire_wizard_t wiz;
    obd_telemetry_snapshot_t snap;
    (void)memset(&snap, 0, sizeof(snap));
    add_pending_dtc(&snap, "P0302"); /* Mode 07 pending misfire on Cyl 2 */

    assert(ui_misfire_wizard_start(&wiz, &snap) == UI_WIZ_ACT_REFRESH_DTCS);
    assert(wiz.step == UI_WIZ_BASELINE);
    assert(wiz.target_cyl == 2U);
    assert(wiz.swap_cyl == 3U);

    /* Rotate swap cylinder selection and ensure target_cyl (2) is skipped */
    ui_misfire_wizard_on_rotate(&wiz, +1);
    assert(wiz.swap_cyl == 4U);
    ui_misfire_wizard_on_rotate(&wiz, +1);
    assert(wiz.swap_cyl == 1U);
    ui_misfire_wizard_on_rotate(&wiz, +1);
    assert(wiz.swap_cyl == 3U); /* Skipped 2 */

    /* Step 1 -> Step 2 (Swap Coils) */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);
    assert(wiz.step == UI_WIZ_SWAP_COILS);

    /* Step 2 -> Step 3 (Mode 04 clear + run engine) */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_CLEAR_DTCS);
    assert(wiz.step == UI_WIZ_COIL_RUN_ENGINE);

    /* First scan: no fault yet -> requests refresh & increments counter */
    (void)memset(&snap, 0, sizeof(snap));
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_REFRESH_DTCS);
    assert(wiz.step == UI_WIZ_COIL_RUN_ENGINE);
    assert(wiz.last_scan_empty == true);
    assert(wiz.scan_attempts == 1U);

    /* Second scan: misfire moved to Cyl 3 (pending) -> Faulty Ignition Coil! */
    add_pending_dtc(&snap, "P0303");
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);
    assert(wiz.step == UI_WIZ_RESULT);
    assert(wiz.verdict == UI_WIZ_VERDICT_FAULTY_COIL);
    assert(wiz.last_scan_empty == false);
}

static void test_plug_swap_detects_faulty_plug(void) {
    ui_misfire_wizard_t wiz;
    obd_telemetry_snapshot_t snap;
    (void)memset(&snap, 0, sizeof(snap));
    add_stored_dtc(&snap, "P0301");

    (void)ui_misfire_wizard_start(&wiz, &snap);
    assert(wiz.target_cyl == 1U);
    assert(wiz.swap_cyl == 2U);

    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);       /* -> SWAP_COILS */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_CLEAR_DTCS); /* -> COIL_RUN */

    /* Fault stayed on Cyl 1 -> Coil OK -> SWAP_PLUGS */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);
    assert(wiz.step == UI_WIZ_SWAP_PLUGS);

    /* -> PLUG_RUN_ENGINE with Mode 04 clear */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_CLEAR_DTCS);
    assert(wiz.step == UI_WIZ_PLUG_RUN_ENGINE);

    /* Misfire moved to Cyl 2 -> Faulty Spark Plug! */
    (void)memset(&snap, 0, sizeof(snap));
    add_pending_dtc(&snap, "P0302");
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);
    assert(wiz.step == UI_WIZ_RESULT);
    assert(wiz.verdict == UI_WIZ_VERDICT_FAULTY_PLUG);
}

static void test_injector_or_mechanical_with_p020x(void) {
    ui_misfire_wizard_t wiz;
    obd_telemetry_snapshot_t snap;
    (void)memset(&snap, 0, sizeof(snap));
    add_stored_dtc(&snap, "P0306"); /* Auto-expands cyl_count to 6 */
    add_stored_dtc(&snap, "P0206"); /* Matching injector circuit DTC */

    (void)ui_misfire_wizard_start(&wiz, &snap);
    assert(wiz.cyl_count == 6U);
    assert(wiz.target_cyl == 6U);
    assert(wiz.swap_cyl == 5U);
    assert(wiz.injector_dtc_present == true);

    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);       /* SWAP_COILS */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_CLEAR_DTCS); /* COIL_RUN */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);       /* SWAP_PLUGS */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_CLEAR_DTCS); /* PLUG_RUN */

    /* Still on Cyl 6 -> Injector or Mechanical */
    assert(ui_misfire_wizard_on_enter(&wiz, &snap) == UI_WIZ_ACT_NONE);
    assert(wiz.step == UI_WIZ_RESULT);
    assert(wiz.verdict == UI_WIZ_VERDICT_INJECTOR_OR_MECH);
    assert(wiz.injector_dtc_present == true);
}

int main(void) {
    test_no_misfire_and_exit();
    test_coil_circuit_immediate_verdict();
    test_random_misfire_p0300();
    test_coil_swap_detects_faulty_coil();
    test_plug_swap_detects_faulty_plug();
    test_injector_or_mechanical_with_p020x();
    printf("[PASS] All ui_misfire_wizard SOP tests passed!\n");
    return 0;
}
