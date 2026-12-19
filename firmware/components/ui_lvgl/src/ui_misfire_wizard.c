#include "ui_misfire_wizard.h"

#include <string.h>

typedef struct {
    uint8_t coil_circuit_cyl; /* 1..8 from P0351..P0358, 0 if none */
    uint8_t misfire_cyl;      /* 1..8 from P0301..P0308, 0 if none */
    uint8_t misfire_mask;     /* Bit (cyl-1) set for every P0301..P0308 found */
    uint8_t coil_mask;        /* Bit (cyl-1) set for every P0351..P0358 found */
    uint8_t injector_mask;    /* Bit (cyl-1) set for every P0201..P0208 found */
    bool has_p0300;
    char coil_code[OBD_DTC_STR_LEN];
    char misfire_code[OBD_DTC_STR_LEN];
} dtc_scan_summary_t;

static void inspect_dtc_list(const obd_dtc_t *list, size_t count, dtc_scan_summary_t *out) {
    if (list == NULL || out == NULL) {
        return;
    }

    for (size_t i = 0U; i < count; ++i) {
        const char *c = list[i].code;
        if (c[0] != 'P' || c[1] != '0' || c[2] == '\0' || c[3] == '\0' || c[4] == '\0') {
            continue;
        }

        if (c[2] == '3' && c[3] == '5' && c[4] >= '1' && c[4] <= '8') {
            const uint8_t cyl = (uint8_t)(c[4] - '0');
            out->coil_mask |= (uint8_t)(1U << (cyl - 1U));
            if (out->coil_circuit_cyl == 0U) {
                out->coil_circuit_cyl = cyl;
                (void)memcpy(out->coil_code, c, OBD_DTC_STR_LEN);
            }
        } else if (c[2] == '3' && c[3] == '0' && c[4] >= '1' && c[4] <= '8') {
            const uint8_t cyl = (uint8_t)(c[4] - '0');
            out->misfire_mask |= (uint8_t)(1U << (cyl - 1U));
            if (out->misfire_cyl == 0U) {
                out->misfire_cyl = cyl;
                (void)memcpy(out->misfire_code, c, OBD_DTC_STR_LEN);
            }
        } else if (c[2] == '3' && c[3] == '0' && c[4] == '0') {
            out->has_p0300 = true;
        } else if (c[2] == '2' && c[3] == '0' && c[4] >= '1' && c[4] <= '8') {
            const uint8_t cyl = (uint8_t)(c[4] - '0');
            out->injector_mask |= (uint8_t)(1U << (cyl - 1U));
        }
    }
}

static void scan_snapshot(const obd_telemetry_snapshot_t *snap, dtc_scan_summary_t *out) {
    (void)memset(out, 0, sizeof(*out));
    if (snap == NULL) {
        return;
    }
    /* Scan both Mode 03 (stored) and Mode 07 (pending) */
    inspect_dtc_list(snap->dtcs, snap->dtc_count, out);
    inspect_dtc_list(snap->pending_dtcs, snap->pending_dtc_count, out);
}

static uint8_t pick_default_swap_cyl(uint8_t target_cyl, uint8_t cyl_count, uint8_t misfire_mask) {
    /* Prefer healthy immediate neighbor (target + 1, then target - 1, then any non-misfiring) */
    if (target_cyl < cyl_count) {
        const uint8_t cand = (uint8_t)(target_cyl + 1U);
        if ((misfire_mask & (uint8_t)(1U << (cand - 1U))) == 0U) {
            return cand;
        }
    }
    if (target_cyl > 1U) {
        const uint8_t cand = (uint8_t)(target_cyl - 1U);
        if ((misfire_mask & (uint8_t)(1U << (cand - 1U))) == 0U) {
            return cand;
        }
    }
    for (uint8_t c = 1U; c <= cyl_count; ++c) {
        if (c != target_cyl && (misfire_mask & (uint8_t)(1U << (c - 1U))) == 0U) {
            return c;
        }
    }
    return (target_cyl < cyl_count) ? (uint8_t)(target_cyl + 1U) : 1U;
}

static bool has_cyl_bit(uint8_t mask, uint8_t cyl) {
    if (cyl < 1U || cyl > UI_WIZARD_MAX_CYLINDERS) {
        return false;
    }
    return (mask & (uint8_t)(1U << (cyl - 1U))) != 0U;
}

void ui_misfire_wizard_init(ui_misfire_wizard_t *wiz) {
    if (wiz == NULL) {
        return;
    }
    (void)memset(wiz, 0, sizeof(*wiz));
    wiz->step = UI_WIZ_INACTIVE;
    wiz->verdict = UI_WIZ_VERDICT_NONE;
    wiz->cyl_count = UI_WIZARD_MIN_CYLINDERS;
}

bool ui_misfire_wizard_is_active(const ui_misfire_wizard_t *wiz) {
    return (wiz != NULL) && (wiz->step != UI_WIZ_INACTIVE);
}

ui_wizard_action_t ui_misfire_wizard_start(ui_misfire_wizard_t *wiz,
                                           const obd_telemetry_snapshot_t *snap) {
    if (wiz == NULL) {
        return UI_WIZ_ACT_NONE;
    }

    ui_misfire_wizard_init(wiz);

    dtc_scan_summary_t s;
    scan_snapshot(snap, &s);

    /* Priority 1: P035x electrical coil circuit fault -> immediate verdict */
    if (s.coil_circuit_cyl != 0U) {
        wiz->target_cyl = s.coil_circuit_cyl;
        if (wiz->target_cyl > wiz->cyl_count) {
            wiz->cyl_count = wiz->target_cyl;
        }
        (void)memcpy(wiz->trigger_code, s.coil_code, OBD_DTC_STR_LEN);
        wiz->verdict = UI_WIZ_VERDICT_COIL_CIRCUIT;
        wiz->step = UI_WIZ_RESULT;
        return UI_WIZ_ACT_REFRESH_DTCS;
    }

    /* Priority 2: P030x specific cylinder misfire -> enter Baseline SOP */
    if (s.misfire_cyl != 0U) {
        wiz->target_cyl = s.misfire_cyl;
        if (wiz->target_cyl > wiz->cyl_count) {
            wiz->cyl_count = wiz->target_cyl;
        }
        wiz->swap_cyl = pick_default_swap_cyl(wiz->target_cyl, wiz->cyl_count, s.misfire_mask);
        wiz->injector_dtc_present = has_cyl_bit(s.injector_mask, wiz->target_cyl);
        (void)memcpy(wiz->trigger_code, s.misfire_code, OBD_DTC_STR_LEN);
        wiz->step = UI_WIZ_BASELINE;
        return UI_WIZ_ACT_REFRESH_DTCS;
    }

    /* Priority 3: P0300 random/multi-cylinder misfire -> warn shared system fault */
    if (s.has_p0300) {
        (void)memcpy(wiz->trigger_code, "P0300", 6U);
        wiz->verdict = UI_WIZ_VERDICT_RANDOM_MISFIRE;
        wiz->step = UI_WIZ_RESULT;
        return UI_WIZ_ACT_REFRESH_DTCS;
    }

    /* No misfire codes detected */
    wiz->verdict = UI_WIZ_VERDICT_NO_MISFIRE;
    wiz->step = UI_WIZ_RESULT;
    return UI_WIZ_ACT_REFRESH_DTCS;
}

void ui_misfire_wizard_on_rotate(ui_misfire_wizard_t *wiz, int delta) {
    if (wiz == NULL || wiz->step != UI_WIZ_BASELINE || delta == 0) {
        return;
    }
    if (wiz->cyl_count < 2U || wiz->target_cyl == 0U) {
        return;
    }

    const int dir = (delta > 0) ? 1 : -1;
    uint8_t cand = wiz->swap_cyl;
    for (uint8_t tries = 0U; tries < wiz->cyl_count; ++tries) {
        int next = (int)cand + dir;
        if (next > (int)wiz->cyl_count) {
            next = 1;
        } else if (next < 1) {
            next = (int)wiz->cyl_count;
        }
        cand = (uint8_t)next;
        if (cand != wiz->target_cyl) {
            wiz->swap_cyl = cand;
            return;
        }
    }
}

ui_wizard_action_t ui_misfire_wizard_on_enter(ui_misfire_wizard_t *wiz,
                                              const obd_telemetry_snapshot_t *snap) {
    if (wiz == NULL || wiz->step == UI_WIZ_INACTIVE) {
        return UI_WIZ_ACT_NONE;
    }

    dtc_scan_summary_t s;
    switch (wiz->step) {
        case UI_WIZ_BASELINE:
            wiz->step = UI_WIZ_SWAP_COILS;
            return UI_WIZ_ACT_NONE;

        case UI_WIZ_SWAP_COILS:
            wiz->scan_attempts = 0U;
            wiz->last_scan_empty = false;
            wiz->step = UI_WIZ_COIL_RUN_ENGINE;
            return UI_WIZ_ACT_CLEAR_DTCS;

        case UI_WIZ_COIL_RUN_ENGINE:
            scan_snapshot(snap, &s);
            if (has_cyl_bit(s.misfire_mask, wiz->swap_cyl) ||
                has_cyl_bit(s.coil_mask, wiz->swap_cyl)) {
                wiz->verdict = UI_WIZ_VERDICT_FAULTY_COIL;
                wiz->step = UI_WIZ_RESULT;
                wiz->last_scan_empty = false;
                return UI_WIZ_ACT_NONE;
            }
            if (has_cyl_bit(s.misfire_mask, wiz->target_cyl)) {
                wiz->injector_dtc_present =
                    wiz->injector_dtc_present || has_cyl_bit(s.injector_mask, wiz->target_cyl);
                wiz->step = UI_WIZ_SWAP_PLUGS;
                wiz->last_scan_empty = false;
                return UI_WIZ_ACT_NONE;
            }
            /* Fault has not reappeared yet -> request fresh Mode 03/07 poll */
            if (wiz->scan_attempts < 99U) {
                wiz->scan_attempts++;
            }
            wiz->last_scan_empty = true;
            return UI_WIZ_ACT_REFRESH_DTCS;

        case UI_WIZ_SWAP_PLUGS:
            wiz->scan_attempts = 0U;
            wiz->last_scan_empty = false;
            wiz->step = UI_WIZ_PLUG_RUN_ENGINE;
            return UI_WIZ_ACT_CLEAR_DTCS;

        case UI_WIZ_PLUG_RUN_ENGINE:
            scan_snapshot(snap, &s);
            if (has_cyl_bit(s.misfire_mask, wiz->swap_cyl)) {
                wiz->verdict = UI_WIZ_VERDICT_FAULTY_PLUG;
                wiz->step = UI_WIZ_RESULT;
                wiz->last_scan_empty = false;
                return UI_WIZ_ACT_NONE;
            }
            if (has_cyl_bit(s.misfire_mask, wiz->target_cyl)) {
                wiz->injector_dtc_present =
                    wiz->injector_dtc_present || has_cyl_bit(s.injector_mask, wiz->target_cyl);
                wiz->verdict = UI_WIZ_VERDICT_INJECTOR_OR_MECH;
                wiz->step = UI_WIZ_RESULT;
                wiz->last_scan_empty = false;
                return UI_WIZ_ACT_NONE;
            }
            if (wiz->scan_attempts < 99U) {
                wiz->scan_attempts++;
            }
            wiz->last_scan_empty = true;
            return UI_WIZ_ACT_REFRESH_DTCS;

        case UI_WIZ_RESULT:
            /* Re-run baseline scan on Enter */
            return ui_misfire_wizard_start(wiz, snap);

        case UI_WIZ_INACTIVE:
        default:
            return UI_WIZ_ACT_NONE;
    }
}

ui_wizard_action_t ui_misfire_wizard_exit(ui_misfire_wizard_t *wiz) {
    if (wiz == NULL) {
        return UI_WIZ_ACT_NONE;
    }
    ui_misfire_wizard_init(wiz);
    return UI_WIZ_ACT_EXIT;
}

uint8_t ui_misfire_wizard_step_number(const ui_misfire_wizard_t *wiz) {
    if (wiz == NULL) {
        return 0U;
    }
    switch (wiz->step) {
        case UI_WIZ_BASELINE:        return 1U;
        case UI_WIZ_SWAP_COILS:      return 2U;
        case UI_WIZ_COIL_RUN_ENGINE: return 3U;
        case UI_WIZ_SWAP_PLUGS:      return 4U;
        case UI_WIZ_PLUG_RUN_ENGINE: return 5U;
        case UI_WIZ_RESULT:          return 6U;
        case UI_WIZ_INACTIVE:
        default:                     return 0U;
    }
}
