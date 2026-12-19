#ifndef UI_THEME_H
#define UI_THEME_H

#include "ui_state.h"

#include <stdint.h>

typedef struct {
    uint32_t bg;            /* Screen background (Warm Obsidian / Warm Alabaster) */
    uint32_t card;          /* Smoked glass / crisp alabaster card fill */
    uint32_t card_elev;     /* Elevated inner strip / pill background */
    uint32_t divider;       /* Thin subtle card rim & divider */
    uint32_t text;          /* Primary warm text */
    uint32_t muted;         /* Secondary labels & hints */
    uint32_t accent;        /* Golden Amber (gear, mid RPM, pending DTCs) */
    uint32_t copper;        /* Copper-Orange (high RPM, primary highlights) */
    uint32_t green;         /* Sage Green (low RPM, nominal status) */
    uint32_t green_surface; /* Soft sage pill background */
    uint32_t amber_surface; /* Soft amber pill background */
    uint32_t red;           /* Crimson-Terracotta (redline, stored DTCs, alerts) */
    uint32_t red_surface;   /* Soft red pill tint / confirmation surface */
    uint32_t seg_off;       /* Unlit RPM segment & bar track */
    uint32_t pill_text;     /* High-contrast text on solid accent pills */
} ui_theme_palette_t;

static inline const ui_theme_palette_t *ui_theme_get(ui_theme_mode_t mode) {
    /* Warm Obsidian (Night Mode: < 120 lux) */
    static const ui_theme_palette_t NIGHT = {
        .bg            = 0x0E100DU,
        .card          = 0x181B17U,
        .card_elev     = 0x222620U,
        .divider       = 0x2E342DU,
        .text          = 0xF2EFE9U,
        .muted         = 0x9A9B94U,
        .accent        = 0xF5B041U,
        .copper        = 0xE86F2CU,
        .green         = 0x9EC088U,
        .green_surface = 0x1E2A1CU,
        .amber_surface = 0x2E2414U,
        .red           = 0xE5534BU,
        .red_surface   = 0x3A1A18U,
        .seg_off       = 0x242822U,
        .pill_text     = 0x0E100DU
    };

    /* Warm Alabaster (Day Mode: > 250 lux) */
    static const ui_theme_palette_t DAY = {
        .bg            = 0xF4F2EDU,
        .card          = 0xFFFFFFU,
        .card_elev     = 0xEAE6DDU,
        .divider       = 0xD8D3C8U,
        .text          = 0x1B1E1AU,
        .muted         = 0x6B6A64U,
        .accent        = 0xC77D10U,
        .copper        = 0xC8561AU,
        .green         = 0x3F6E3AU,
        .green_surface = 0xE2EDE0U,
        .amber_surface = 0xF8ECDAU,
        .red           = 0xC9352BU,
        .red_surface   = 0xFBE4E2U,
        .seg_off       = 0xE3DFD6U,
        .pill_text     = 0xFFFFFFU
    };

    return (mode == UI_THEME_DAY) ? &DAY : &NIGHT;
}

#endif /* UI_THEME_H */
