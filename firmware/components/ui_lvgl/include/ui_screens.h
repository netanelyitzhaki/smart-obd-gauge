#ifndef UI_SCREENS_H
#define UI_SCREENS_H

#include "obd_telemetry.h"
#include "ui_state.h"

/* Must be called while holding ui_display_lock() */
void ui_screens_init(void);

/* Must be called while holding ui_display_lock() */
void ui_screens_render(const obd_telemetry_snapshot_t *snap, const ui_state_t *state);

#endif /* UI_SCREENS_H */