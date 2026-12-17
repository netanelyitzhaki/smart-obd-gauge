#ifndef UI_THEME_H
#define UI_THEME_H

#include "ui_state.h"

#include <stdint.h>

typedef struct {
    uint32_t bg;
    uint32_t card;
    uint32_t divider;
    uint32_t text;
    uint32_t muted;
    uint32_t accent;      /* Gear digit & mid-range RPM */
    uint32_t green;       /* Low RPM & healthy status */
    uint32_t red;         /* Redline & critical alerts */
    uint32_t red_surface; /* Confirmation bar fill */
    uint32_t seg_off;     /* Unlit RPM LED segment */
} ui_theme_palette_t;

static inline const ui_theme_palette_t *ui_theme_get(ui_theme_mode_t mode) {
    static const ui_theme_palette_t NIGHT = {
        .bg          = 0x000000U,
        .card        = 0x0D1117U,
        .divider     = 0x2D333BU,
        .text        = 0xFFFFFFU,
        .muted       = 0x8B949EU,
        .accent      = 0xF59E0BU,
        .green       = 0x22C55EU,
        .red         = 0xEF4444U,
        .red_surface = 0x7F1D1DU,
        .seg_off     = 0x1F2937U
    };

    static const ui_theme_palette_t DAY = {
        .bg          = 0xFFFFFFU,
        .card        = 0xF8FAFCU,
        .divider     = 0xCBD5E1U,
        .text        = 0x0F172AU,
        .muted       = 0x475569U,
        .accent      = 0xEA580CU,
        .green       = 0x16A34AU,
        .red         = 0xDC2626U,
        .red_surface = 0xDC2626U,
        .seg_off     = 0xE2E8F0U
    };

    return (mode == UI_THEME_DAY) ? &DAY : &NIGHT;
}

#endif /* UI_THEME_H */