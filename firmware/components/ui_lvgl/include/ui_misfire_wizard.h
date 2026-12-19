#ifndef UI_MISFIRE_WIZARD_H
#define UI_MISFIRE_WIZARD_H

#include "obd_telemetry.h"

#include <stdbool.h>
#include <stdint.h>

#define UI_WIZARD_MIN_CYLINDERS 4U
#define UI_WIZARD_MAX_CYLINDERS 8U

typedef enum {
    UI_WIZ_INACTIVE = 0,
    UI_WIZ_BASELINE,        /* Step 1: Lock target cyl X, pick healthy swap cyl Y */
    UI_WIZ_SWAP_COILS,      /* Step 2: Engine OFF, swap coil X <-> Y */
    UI_WIZ_COIL_RUN_ENGINE, /* Step 3: Mode 04 cleared; start engine & press Enter to scan */
    UI_WIZ_SWAP_PLUGS,      /* Step 4: Coil OK -> Engine OFF, return coils, swap plug X <-> Y */
    UI_WIZ_PLUG_RUN_ENGINE, /* Step 5: Mode 04 cleared; start engine & press Enter to scan */
    UI_WIZ_RESULT           /* Final diagnostic verdict */
} ui_wizard_step_t;

typedef enum {
    UI_WIZ_VERDICT_NONE = 0,
    UI_WIZ_VERDICT_NO_MISFIRE,       /* No P030x / P035x detected */
    UI_WIZ_VERDICT_COIL_CIRCUIT,     /* P035x electrical coil circuit fault on target cyl */
    UI_WIZ_VERDICT_RANDOM_MISFIRE,   /* P0300 random/multi-cyl -> check fuel trims/vacuum */
    UI_WIZ_VERDICT_FAULTY_COIL,      /* Misfire moved to Y after coil swap */
    UI_WIZ_VERDICT_FAULTY_PLUG,      /* Misfire moved to Y after spark plug swap */
    UI_WIZ_VERDICT_INJECTOR_OR_MECH  /* Misfire stayed on X -> injector (P020x) or compression */
} ui_wizard_verdict_t;

typedef enum {
    UI_WIZ_ACT_NONE = 0,
    UI_WIZ_ACT_CLEAR_DTCS,   /* Caller should send Mode 04 clear */
    UI_WIZ_ACT_REFRESH_DTCS, /* Caller should trigger immediate Mode 03 + Mode 07 scan */
    UI_WIZ_ACT_EXIT          /* Wizard closed; return to DTC screen */
} ui_wizard_action_t;

typedef struct {
    ui_wizard_step_t step;
    ui_wizard_verdict_t verdict;
    uint8_t cyl_count;             /* 4..8 (auto-expands if cyl > 4 detected) */
    uint8_t target_cyl;            /* Faulty cylinder X (1..8, 0 if none) */
    uint8_t swap_cyl;              /* Healthy neighbor cylinder Y (1..8, 0 if none) */
    uint8_t scan_attempts;         /* Re-scan counter when waiting for fault to reappear */
    bool last_scan_empty;          /* True if last re-scan found no misfire yet */
    bool injector_dtc_present;     /* True if P020X matches target_cyl */
    char trigger_code[OBD_DTC_STR_LEN];
} ui_misfire_wizard_t;

void ui_misfire_wizard_init(ui_misfire_wizard_t *wiz);

bool ui_misfire_wizard_is_active(const ui_misfire_wizard_t *wiz);

ui_wizard_action_t ui_misfire_wizard_start(ui_misfire_wizard_t *wiz,
                                           const obd_telemetry_snapshot_t *snap);

void ui_misfire_wizard_on_rotate(ui_misfire_wizard_t *wiz, int delta);

ui_wizard_action_t ui_misfire_wizard_on_enter(ui_misfire_wizard_t *wiz,
                                              const obd_telemetry_snapshot_t *snap);

ui_wizard_action_t ui_misfire_wizard_exit(ui_misfire_wizard_t *wiz);

uint8_t ui_misfire_wizard_step_number(const ui_misfire_wizard_t *wiz);

#endif /* UI_MISFIRE_WIZARD_H */
