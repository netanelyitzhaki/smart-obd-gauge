#include "ui_screens.h"
#include "ui_theme.h"

#include "lvgl.h"

#include <stdio.h>

#define UI_DISP_W        320
#define UI_DISP_H        240
#define RPM_SEG_COUNT    28U
#define RPM_MAX_VALUE    7000.0f
#define RPM_GREEN_END    12U /* Up to ~3000 RPM */
#define RPM_AMBER_END    22U /* Up to ~5500 RPM */

static lv_obj_t *s_screens[UI_SCREEN_COUNT];
static ui_screen_t s_loaded_screen = UI_SCREEN_COUNT;
static bool s_theme_initialized = false;
static ui_theme_mode_t s_applied_theme = UI_THEME_NIGHT;

/* Screen 1: Motorsport Driving */
static lv_obj_t *s_link_dot;
static lv_obj_t *s_redline_strip;
static lv_obj_t *s_rpm_segs[RPM_SEG_COUNT];
static bool s_rpm_seg_lit[RPM_SEG_COUNT];
static lv_obj_t *s_rpm_scale_lbls[7];
static lv_obj_t *s_dividers[5];
static lv_obj_t *s_drv_titles[5];
static lv_obj_t *s_lbl_coolant;
static lv_obj_t *s_lbl_coolant_pk;
static lv_obj_t *s_lbl_volt;
static lv_obj_t *s_lbl_gear;
static lv_obj_t *s_lbl_boost;
static lv_obj_t *s_lbl_boost_pk;
static lv_obj_t *s_lbl_rpm;
static lv_obj_t *s_lbl_rpm_pk;

/* Screen 2: Diagnostics (2x3 telemetry grid) */
static lv_obj_t *s_diag_hdr;
static lv_obj_t *s_diag_cards[6];
static lv_obj_t *s_diag_titles[6];
static lv_obj_t *s_diag_vals[6]; /* 0:STFT, 1:LTFT, 2:IAT, 3:LOAD, 4:TPS, 5:MAP */

/* Screen 3: DTC Alerts */
static lv_obj_t *s_dtc_header;
static lv_obj_t *s_lbl_dtc_header;
static lv_obj_t *s_dtc_rows[OBD_TELEMETRY_MAX_DTCS];
static lv_obj_t *s_lbl_dtc_code[OBD_TELEMETRY_MAX_DTCS];
static lv_obj_t *s_lbl_dtc_desc[OBD_TELEMETRY_MAX_DTCS];
static lv_obj_t *s_lbl_dtc_empty;
static lv_obj_t *s_dtc_footer;
static lv_obj_t *s_lbl_dtc_footer;

static lv_obj_t *create_base_screen(void) {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

static lv_obj_t *create_rect(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

static lv_obj_t *create_card(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(card, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(card, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_all(card, 6, LV_PART_MAIN);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    return card;
}

static lv_color_t rpm_segment_color(size_t idx, const ui_theme_palette_t *t) {
    if (idx < RPM_GREEN_END) {
        return lv_color_hex(t->green);
    }
    if (idx < RPM_AMBER_END) {
        return lv_color_hex(t->accent);
    }
    return lv_color_hex(t->red);
}

static void build_driving_screen(void) {
    lv_obj_t *scr = create_base_screen();
    s_screens[UI_SCREEN_DRIVING] = scr;

    /* Status dot (top-right) */
    s_link_dot = create_rect(scr, 307, 4, 8, 8);
    lv_obj_set_style_radius(s_link_dot, LV_RADIUS_CIRCLE, LV_PART_MAIN);

    /* Redline marker strip over 6k-7k RPM */
    const lv_coord_t seg_start_x = 8;
    const lv_coord_t seg_w = 8;
    const lv_coord_t seg_step = 11;
    const lv_coord_t red_x = (lv_coord_t)(seg_start_x + (RPM_AMBER_END * seg_step));
    const lv_coord_t red_w = (lv_coord_t)(((RPM_SEG_COUNT - RPM_AMBER_END) * seg_step) - 3);
    s_redline_strip = create_rect(scr, red_x, 8, red_w, 4);

    /* 28 LED-style RPM segments */
    for (size_t i = 0U; i < RPM_SEG_COUNT; ++i) {
        s_rpm_segs[i] = create_rect(scr, (lv_coord_t)(seg_start_x + (i * seg_step)), 15, seg_w, 27);
        lv_obj_set_style_radius(s_rpm_segs[i], 1, LV_PART_MAIN);
        s_rpm_seg_lit[i] = false;
    }

    /* RPM scale labels '1'..'7' */
    for (size_t k = 0U; k < 7U; ++k) {
        char num[2] = {(char)('1' + k), '\0'};
        s_rpm_scale_lbls[k] = lv_label_create(scr);
        lv_label_set_text(s_rpm_scale_lbls[k], num);
        lv_obj_set_style_text_font(s_rpm_scale_lbls[k], &lv_font_montserrat_12, LV_PART_MAIN);
        const lv_coord_t lx = (lv_coord_t)(seg_start_x + (((k + 1U) * 4U - 1U) * seg_step));
        lv_obj_set_pos(s_rpm_scale_lbls[k], lx, 45);
    }

    /* Crisp motorsport grid divider lines */
    s_dividers[0] = create_rect(scr, 0, 64, UI_DISP_W, 1);    /* Top full horizontal */
    s_dividers[1] = create_rect(scr, 106, 64, 1, 176);        /* Left vertical */
    s_dividers[2] = create_rect(scr, 213, 64, 1, 176);        /* Right vertical */
    s_dividers[3] = create_rect(scr, 0, 152, 106, 1);         /* Left mid horizontal */
    s_dividers[4] = create_rect(scr, 214, 152, 106, 1);       /* Right mid horizontal */

    /* Left top: COOLANT */
    s_drv_titles[0] = lv_label_create(scr);
    lv_label_set_text(s_drv_titles[0], "COOLANT");
    lv_obj_set_style_text_font(s_drv_titles[0], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_drv_titles[0], 10, 76);

    s_lbl_coolant = lv_label_create(scr);
    lv_label_set_text(s_lbl_coolant, "--°C");
    lv_obj_set_style_text_font(s_lbl_coolant, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_pos(s_lbl_coolant, 10, 98);

    s_lbl_coolant_pk = lv_label_create(scr);
    lv_label_set_text(s_lbl_coolant_pk, "PK --°C");
    lv_obj_set_style_text_font(s_lbl_coolant_pk, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_lbl_coolant_pk, 10, 130);

    /* Left bottom: VOLT */
    s_drv_titles[1] = lv_label_create(scr);
    lv_label_set_text(s_drv_titles[1], "VOLT");
    lv_obj_set_style_text_font(s_drv_titles[1], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_drv_titles[1], 10, 164);

    s_lbl_volt = lv_label_create(scr);
    lv_label_set_text(s_lbl_volt, "--.-V");
    lv_obj_set_style_text_font(s_lbl_volt, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_pos(s_lbl_volt, 10, 192);

    /* Center: Huge GEAR indicator */
    s_drv_titles[2] = lv_label_create(scr);
    lv_label_set_text(s_drv_titles[2], "GEAR");
    lv_obj_set_style_text_font(s_drv_titles[2], &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(s_drv_titles[2], LV_ALIGN_TOP_MID, 0, 76);

    s_lbl_gear = lv_label_create(scr);
    lv_label_set_text(s_lbl_gear, "N");
    lv_obj_set_style_text_font(s_lbl_gear, &lv_font_montserrat_48, LV_PART_MAIN);
    lv_obj_align(s_lbl_gear, LV_ALIGN_CENTER, 0, 42);

    /* Right top: BOOST BAR */
    s_drv_titles[3] = lv_label_create(scr);
    lv_label_set_text(s_drv_titles[3], "BOOST BAR");
    lv_obj_set_style_text_font(s_drv_titles[3], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_drv_titles[3], 224, 76);

    s_lbl_boost = lv_label_create(scr);
    lv_label_set_text(s_lbl_boost, "0.0");
    lv_obj_set_style_text_font(s_lbl_boost, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_pos(s_lbl_boost, 224, 98);

    s_lbl_boost_pk = lv_label_create(scr);
    lv_label_set_text(s_lbl_boost_pk, "PK +0.0");
    lv_obj_set_style_text_font(s_lbl_boost_pk, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_lbl_boost_pk, 224, 130);

    /* Right bottom: RPM */
    s_drv_titles[4] = lv_label_create(scr);
    lv_label_set_text(s_drv_titles[4], "RPM");
    lv_obj_set_style_text_font(s_drv_titles[4], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_drv_titles[4], 224, 164);

    s_lbl_rpm = lv_label_create(scr);
    lv_label_set_text(s_lbl_rpm, "0");
    lv_obj_set_style_text_font(s_lbl_rpm, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_pos(s_lbl_rpm, 224, 186);

    s_lbl_rpm_pk = lv_label_create(scr);
    lv_label_set_text(s_lbl_rpm_pk, "PK 0");
    lv_obj_set_style_text_font(s_lbl_rpm_pk, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_lbl_rpm_pk, 224, 218);
}

static void build_diagnostics_screen(void) {
    static const char *TITLES[6] = {"STFT", "LTFT", "IAT", "LOAD", "TPS", "MAP"};
    static const lv_coord_t XS[6] = {10, 164, 10, 164, 10, 164};
    static const lv_coord_t YS[6] = {32, 32, 100, 100, 168, 168};

    lv_obj_t *scr = create_base_screen();
    s_screens[UI_SCREEN_DIAGNOSTICS] = scr;

    s_diag_hdr = lv_label_create(scr);
    lv_label_set_text(s_diag_hdr, "OBD-II LIVE  |  TELEMETRY");
    lv_obj_set_style_text_font(s_diag_hdr, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_pos(s_diag_hdr, 12, 8);

    for (size_t i = 0U; i < 6U; ++i) {
        s_diag_cards[i] = create_card(scr, XS[i], YS[i], 146, 60);

        s_diag_titles[i] = lv_label_create(s_diag_cards[i]);
        lv_label_set_text(s_diag_titles[i], TITLES[i]);
        lv_obj_set_style_text_font(s_diag_titles[i], &lv_font_montserrat_12, LV_PART_MAIN);
        lv_obj_align(s_diag_titles[i], LV_ALIGN_TOP_LEFT, 2, 0);

        s_diag_vals[i] = lv_label_create(s_diag_cards[i]);
        lv_label_set_text(s_diag_vals[i], "--");
        lv_obj_set_style_text_font(s_diag_vals[i], &lv_font_montserrat_20, LV_PART_MAIN);
        lv_obj_align(s_diag_vals[i], LV_ALIGN_BOTTOM_MID, 0, -2);
    }
}

static void build_dtc_screen(void) {
    lv_obj_t *scr = create_base_screen();
    s_screens[UI_SCREEN_DTC_ALERTS] = scr;

    s_dtc_header = create_rect(scr, 0, 0, UI_DISP_W, 36);
    s_lbl_dtc_header = lv_label_create(s_dtc_header);
    lv_label_set_text(s_lbl_dtc_header, "NO ACTIVE DTCs");
    lv_obj_set_style_text_font(s_lbl_dtc_header, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_dtc_header, lv_color_hex(0xFFFFFFU), LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_header);

    for (size_t i = 0U; i < OBD_TELEMETRY_MAX_DTCS; ++i) {
        const lv_coord_t y = (lv_coord_t)(44 + (i * 36));
        s_dtc_rows[i] = create_card(scr, 10, y, 300, 32);
        lv_obj_set_style_pad_hor(s_dtc_rows[i], 8, LV_PART_MAIN);
        lv_obj_set_style_pad_ver(s_dtc_rows[i], 4, LV_PART_MAIN);

        s_lbl_dtc_code[i] = lv_label_create(s_dtc_rows[i]);
        lv_obj_set_style_text_font(s_lbl_dtc_code[i], &lv_font_montserrat_14, LV_PART_MAIN);
        lv_obj_align(s_lbl_dtc_code[i], LV_ALIGN_LEFT_MID, 0, 0);

        s_lbl_dtc_desc[i] = lv_label_create(s_dtc_rows[i]);
        lv_obj_set_style_text_font(s_lbl_dtc_desc[i], &lv_font_montserrat_12, LV_PART_MAIN);
        lv_obj_align(s_lbl_dtc_desc[i], LV_ALIGN_LEFT_MID, 68, 0);
        lv_obj_add_flag(s_dtc_rows[i], LV_OBJ_FLAG_HIDDEN);
    }

    s_lbl_dtc_empty = lv_label_create(scr);
    lv_label_set_text(s_lbl_dtc_empty, "All engine systems nominal.");
    lv_obj_set_style_text_font(s_lbl_dtc_empty, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(s_lbl_dtc_empty, LV_ALIGN_CENTER, 0, -6);

    s_dtc_footer = create_card(scr, 10, 196, 300, 34);
    s_lbl_dtc_footer = lv_label_create(s_dtc_footer);
    lv_label_set_text(s_lbl_dtc_footer, "[HOLD 2s] CLEAR DTCs");
    lv_obj_set_style_text_font(s_lbl_dtc_footer, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_footer);
}

static void apply_theme(ui_theme_mode_t mode) {
    const ui_theme_palette_t *t = ui_theme_get(mode);
    s_theme_initialized = true;
    s_applied_theme = mode;

    const lv_color_t bg = lv_color_hex(t->bg);
    const lv_color_t card = lv_color_hex(t->card);
    const lv_color_t div = lv_color_hex(t->divider);
    const lv_color_t txt = lv_color_hex(t->text);
    const lv_color_t muted = lv_color_hex(t->muted);
    const lv_color_t accent = lv_color_hex(t->accent);
    const lv_color_t red = lv_color_hex(t->red);
    const lv_color_t seg_off = lv_color_hex(t->seg_off);

    for (size_t s = 0U; s < UI_SCREEN_COUNT; ++s) {
        lv_obj_set_style_bg_color(s_screens[s], bg, LV_PART_MAIN);
    }

    /* Screen 1 */
    lv_obj_set_style_bg_color(s_redline_strip, red, LV_PART_MAIN);
    for (size_t i = 0U; i < RPM_SEG_COUNT; ++i) {
        lv_obj_set_style_bg_color(s_rpm_segs[i],
                                  s_rpm_seg_lit[i] ? rpm_segment_color(i, t) : seg_off,
                                  LV_PART_MAIN);
    }
    for (size_t k = 0U; k < 7U; ++k) {
        lv_obj_set_style_text_color(s_rpm_scale_lbls[k], txt, LV_PART_MAIN);
    }
    for (size_t d = 0U; d < 5U; ++d) {
        lv_obj_set_style_bg_color(s_dividers[d], div, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_drv_titles[d], muted, LV_PART_MAIN);
    }
    lv_obj_set_style_text_color(s_lbl_coolant, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_coolant_pk, muted, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_volt, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_gear, accent, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_boost, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_boost_pk, accent, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_rpm, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_rpm_pk, muted, LV_PART_MAIN);

    /* Screen 2 */
    lv_obj_set_style_text_color(s_diag_hdr, muted, LV_PART_MAIN);
    for (size_t i = 0U; i < 6U; ++i) {
        lv_obj_set_style_bg_color(s_diag_cards[i], card, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[i], div, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_diag_titles[i], muted, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_diag_vals[i], txt, LV_PART_MAIN);
    }

    /* Screen 3 */
    lv_obj_set_style_text_color(s_lbl_dtc_empty, muted, LV_PART_MAIN);
    for (size_t i = 0U; i < OBD_TELEMETRY_MAX_DTCS; ++i) {
        lv_obj_set_style_bg_color(s_dtc_rows[i], card, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_dtc_rows[i], div, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_lbl_dtc_code[i], red, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_lbl_dtc_desc[i], txt, LV_PART_MAIN);
    }
    lv_obj_set_style_border_color(s_dtc_footer, red, LV_PART_MAIN);
}

void ui_screens_init(void) {
    build_driving_screen();
    build_diagnostics_screen();
    build_dtc_screen();
    apply_theme(UI_THEME_NIGHT);
    s_loaded_screen = UI_SCREEN_DRIVING;
    lv_scr_load(s_screens[UI_SCREEN_DRIVING]);
}

void ui_screens_render(const obd_telemetry_snapshot_t *snap, const ui_state_t *state) {
    if (snap == NULL || state == NULL) {
        return;
    }

    if (!s_theme_initialized || state->theme_mode != s_applied_theme) {
        apply_theme(state->theme_mode);
    }

    if (state->active_screen < UI_SCREEN_COUNT && state->active_screen != s_loaded_screen) {
        s_loaded_screen = state->active_screen;
        lv_scr_load(s_screens[s_loaded_screen]);
    }

    const ui_theme_palette_t *t = ui_theme_get(state->theme_mode);
    char buf[48];

    if (state->active_screen == UI_SCREEN_DRIVING) {
        const lv_color_t dot_col = (snap->link_state == OBD_LINK_ONLINE)
                                       ? lv_color_hex(t->green)
                                       : lv_color_hex(t->red);
        lv_obj_set_style_bg_color(s_link_dot, dot_col, LV_PART_MAIN);

        float clamped_rpm = snap->rpm;
        if (clamped_rpm < 0.0f) {
            clamped_rpm = 0.0f;
        }
        if (clamped_rpm > RPM_MAX_VALUE) {
            clamped_rpm = RPM_MAX_VALUE;
        }
        const size_t lit_count = (size_t)((clamped_rpm / RPM_MAX_VALUE) * (float)RPM_SEG_COUNT + 0.5f);
        const lv_color_t off_col = lv_color_hex(t->seg_off);

        for (size_t i = 0U; i < RPM_SEG_COUNT; ++i) {
            const bool should_light = (i < lit_count);
            if (should_light != s_rpm_seg_lit[i]) {
                s_rpm_seg_lit[i] = should_light;
                lv_obj_set_style_bg_color(s_rpm_segs[i],
                                          should_light ? rpm_segment_color(i, t) : off_col,
                                          LV_PART_MAIN);
            }
        }

        const bool coolant_warn = (snap->alert_flags & OBD_ALERT_COOLANT_HIGH) != 0U;
        lv_obj_set_style_text_color(s_lbl_coolant,
                                    lv_color_hex(coolant_warn ? t->red : t->text),
                                    LV_PART_MAIN);
        (void)snprintf(buf, sizeof(buf), "%.0f°C", snap->coolant_c);
        lv_label_set_text(s_lbl_coolant, buf);

        const bool volt_warn = (snap->alert_flags & OBD_ALERT_VOLT_LOW) != 0U;
        lv_obj_set_style_text_color(s_lbl_volt,
                                    lv_color_hex(volt_warn ? t->red : t->text),
                                    LV_PART_MAIN);
        (void)snprintf(buf, sizeof(buf), "%.1fV", snap->voltage_v);
        lv_label_set_text(s_lbl_volt, buf);

        if (snap->gear >= 1U && snap->gear <= 6U) {
            (void)snprintf(buf, sizeof(buf), "%u", (unsigned)snap->gear);
        } else {
            (void)snprintf(buf, sizeof(buf), "N");
        }
        lv_label_set_text(s_lbl_gear, buf);

        (void)snprintf(buf, sizeof(buf), "%+.1f", snap->boost_bar);
        lv_label_set_text(s_lbl_boost, buf);

        (void)snprintf(buf, sizeof(buf), "%.0f", snap->rpm);
        lv_label_set_text(s_lbl_rpm, buf);

        if (state->peaks.initialized) {
            (void)snprintf(buf, sizeof(buf), "PK %.0f°C", state->peaks.max_coolant_c);
            lv_label_set_text(s_lbl_coolant_pk, buf);
            (void)snprintf(buf, sizeof(buf), "PK %+.1f", state->peaks.max_boost_bar);
            lv_label_set_text(s_lbl_boost_pk, buf);
            (void)snprintf(buf, sizeof(buf), "PK %.0f", state->peaks.max_rpm);
            lv_label_set_text(s_lbl_rpm_pk, buf);
        } else {
            lv_label_set_text(s_lbl_coolant_pk, "PK --°C");
            lv_label_set_text(s_lbl_boost_pk, "PK --");
            lv_label_set_text(s_lbl_rpm_pk, "PK --");
        }
    } else if (state->active_screen == UI_SCREEN_DIAGNOSTICS) {
        const bool trim_warn = (snap->alert_flags & OBD_ALERT_FUEL_TRIM_HIGH) != 0U;
        const bool iat_warn = (snap->alert_flags & OBD_ALERT_IAT_HIGH) != 0U;

        if (trim_warn && iat_warn) {
            lv_label_set_text(s_diag_hdr, "WARN: FUEL TRIM + IAT HIGH!");
            lv_obj_set_style_text_color(s_diag_hdr, lv_color_hex(t->red), LV_PART_MAIN);
        } else if (trim_warn) {
            lv_label_set_text(s_diag_hdr, "WARN: FUEL TRIM ANOMALY!");
            lv_obj_set_style_text_color(s_diag_hdr, lv_color_hex(t->red), LV_PART_MAIN);
        } else if (iat_warn) {
            lv_label_set_text(s_diag_hdr, "WARN: INTAKE TEMP HIGH!");
            lv_obj_set_style_text_color(s_diag_hdr, lv_color_hex(t->accent), LV_PART_MAIN);
        } else {
            lv_label_set_text(s_diag_hdr, "OBD-II LIVE  |  TELEMETRY");
            lv_obj_set_style_text_color(s_diag_hdr, lv_color_hex(t->muted), LV_PART_MAIN);
        }

        const lv_color_t trim_col = lv_color_hex(trim_warn ? t->red : t->text);
        const lv_color_t trim_bdr = lv_color_hex(trim_warn ? t->red : t->divider);
        lv_obj_set_style_text_color(s_diag_vals[0], trim_col, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[0], trim_bdr, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_diag_vals[1], trim_col, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[1], trim_bdr, LV_PART_MAIN);

        const lv_color_t iat_col = lv_color_hex(iat_warn ? t->accent : t->text);
        const lv_color_t iat_bdr = lv_color_hex(iat_warn ? t->accent : t->divider);
        lv_obj_set_style_text_color(s_diag_vals[2], iat_col, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[2], iat_bdr, LV_PART_MAIN);

        (void)snprintf(buf, sizeof(buf), "%+.1f%%", snap->stft_pct);
        lv_label_set_text(s_diag_vals[0], buf);

        (void)snprintf(buf, sizeof(buf), "%+.1f%%", snap->ltft_pct);
        lv_label_set_text(s_diag_vals[1], buf);

        (void)snprintf(buf, sizeof(buf), "%.0f°C", snap->intake_c);
        lv_label_set_text(s_diag_vals[2], buf);

        (void)snprintf(buf, sizeof(buf), "%.0f%%", snap->engine_load_pct);
        lv_label_set_text(s_diag_vals[3], buf);

        (void)snprintf(buf, sizeof(buf), "%.0f%%", snap->throttle_pct);
        lv_label_set_text(s_diag_vals[4], buf);

        (void)snprintf(buf, sizeof(buf), "%.0f kPa", snap->map_kpa);
        lv_label_set_text(s_diag_vals[5], buf);
    } else if (state->active_screen == UI_SCREEN_DTC_ALERTS) {
        const size_t total_dtcs = snap->dtc_count + snap->pending_dtc_count;

        if (total_dtcs == 0U) {
            lv_obj_set_style_bg_color(s_dtc_header, lv_color_hex(t->green), LV_PART_MAIN);
            lv_label_set_text(s_lbl_dtc_header, "0 ACTIVE / PENDING DTCs");
            lv_obj_clear_flag(s_lbl_dtc_empty, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_dtc_footer, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (snap->dtc_count > 0U && snap->pending_dtc_count > 0U) {
                lv_obj_set_style_bg_color(s_dtc_header, lv_color_hex(t->red), LV_PART_MAIN);
                (void)snprintf(buf, sizeof(buf), "%u STORED  |  %u PENDING",
                               (unsigned)snap->dtc_count,
                               (unsigned)snap->pending_dtc_count);
            } else if (snap->dtc_count > 0U) {
                lv_obj_set_style_bg_color(s_dtc_header, lv_color_hex(t->red), LV_PART_MAIN);
                (void)snprintf(buf, sizeof(buf), "%u STORED DTC%s",
                               (unsigned)snap->dtc_count,
                               (snap->dtc_count == 1U) ? "" : "s");
            } else {
                lv_obj_set_style_bg_color(s_dtc_header, lv_color_hex(t->accent), LV_PART_MAIN);
                (void)snprintf(buf, sizeof(buf), "%u PENDING DTC%s",
                               (unsigned)snap->pending_dtc_count,
                               (snap->pending_dtc_count == 1U) ? "" : "s");
            }
            lv_label_set_text(s_lbl_dtc_header, buf);
            lv_obj_add_flag(s_lbl_dtc_empty, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(s_dtc_footer, LV_OBJ_FLAG_HIDDEN);

            if (state->clear_state == UI_DTC_CLEAR_CONFIRM) {
                lv_obj_set_style_bg_color(s_dtc_footer, lv_color_hex(t->red_surface), LV_PART_MAIN);
                lv_label_set_text(s_lbl_dtc_footer, "HOLD AGAIN TO CONFIRM CLEAR");
                lv_obj_set_style_text_color(s_lbl_dtc_footer, lv_color_hex(0xFFFFFFU), LV_PART_MAIN);
            } else {
                lv_obj_set_style_bg_color(s_dtc_footer, lv_color_hex(t->card), LV_PART_MAIN);
                lv_label_set_text(s_lbl_dtc_footer, "[HOLD 2s] CLEAR DTCs");
                lv_obj_set_style_text_color(s_lbl_dtc_footer, lv_color_hex(t->red), LV_PART_MAIN);
            }
        }

        size_t row = 0U;
        for (size_t i = 0U; i < snap->dtc_count && row < OBD_TELEMETRY_MAX_DTCS; ++i, ++row) {
            (void)snprintf(buf, sizeof(buf), "[%s]", snap->dtcs[i].code);
            lv_label_set_text(s_lbl_dtc_code[row], buf);
            lv_obj_set_style_text_color(s_lbl_dtc_code[row], lv_color_hex(t->red), LV_PART_MAIN);
            lv_label_set_text(s_lbl_dtc_desc[row], ui_dtc_lookup_description(snap->dtcs[i].code));
            lv_obj_clear_flag(s_dtc_rows[row], LV_OBJ_FLAG_HIDDEN);
        }
        for (size_t i = 0U; i < snap->pending_dtc_count && row < OBD_TELEMETRY_MAX_DTCS; ++i, ++row) {
            (void)snprintf(buf, sizeof(buf), "*%s", snap->pending_dtcs[i].code);
            lv_label_set_text(s_lbl_dtc_code[row], buf);
            lv_obj_set_style_text_color(s_lbl_dtc_code[row], lv_color_hex(t->accent), LV_PART_MAIN);
            (void)snprintf(buf, sizeof(buf), "(PND) %s",
                           ui_dtc_lookup_description(snap->pending_dtcs[i].code));
            lv_label_set_text(s_lbl_dtc_desc[row], buf);
            lv_obj_clear_flag(s_dtc_rows[row], LV_OBJ_FLAG_HIDDEN);
        }
        for (; row < OBD_TELEMETRY_MAX_DTCS; ++row) {
            lv_obj_add_flag(s_dtc_rows[row], LV_OBJ_FLAG_HIDDEN);
        }
    }
}