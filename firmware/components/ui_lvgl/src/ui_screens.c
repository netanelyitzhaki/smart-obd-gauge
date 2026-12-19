#include "ui_screens.h"
#include "ui_theme.h"

#include "lvgl.h"

#include <stdio.h>
#include <string.h>

#define UI_DISP_W        320
#define UI_DISP_H        240
#define RPM_SEG_COUNT    28U
#define RPM_MAX_VALUE    7000.0f
#define RPM_GREEN_END    12U /* 0 .. 3000 RPM: Sage Green */
#define RPM_AMBER_END    22U /* 3000 .. 5500 RPM: Golden Amber */
#define RPM_COPPER_END   25U /* 5500 .. 6250 RPM: Copper-Orange; 25..27: Redline */

static lv_obj_t *s_screens[UI_SCREEN_COUNT];
static lv_obj_t *s_wizard_screen;
static ui_screen_t s_loaded_screen = UI_SCREEN_COUNT;
static bool s_wizard_loaded = false;
static bool s_theme_initialized = false;
static ui_theme_mode_t s_applied_theme = UI_THEME_NIGHT;

/* Screen 1: Warm Obsidian / Alabaster Driving */
static lv_obj_t *s_link_dot;
static lv_obj_t *s_redline_strip;
static lv_obj_t *s_rpm_segs[RPM_SEG_COUNT];
static bool s_rpm_seg_lit[RPM_SEG_COUNT];
static lv_obj_t *s_rpm_scale_lbls[7];
static lv_obj_t *s_drv_cards[4]; /* 0:Coolant, 1:Volt, 2:Boost, 3:RPM */
static lv_obj_t *s_drv_titles[5]; /* 0..3 cards + 4:GEAR */
static lv_obj_t *s_gear_arc;
static lv_obj_t *s_lbl_speed;
static lv_obj_t *s_lbl_coolant;
static lv_obj_t *s_lbl_coolant_pk;
static lv_obj_t *s_lbl_volt;
static lv_obj_t *s_lbl_volt_sub;
static lv_obj_t *s_lbl_gear;
static lv_obj_t *s_lbl_boost;
static lv_obj_t *s_lbl_boost_pk;
static lv_obj_t *s_lbl_rpm;
static lv_obj_t *s_lbl_rpm_pk;

/* Screen 2: Diagnostics (2x3 telemetry grid with mini bars) */
static lv_obj_t *s_diag_title_lbl;
static lv_obj_t *s_diag_pill;
static lv_obj_t *s_diag_pill_lbl;
static lv_obj_t *s_diag_cards[6];
static lv_obj_t *s_diag_titles[6];
static lv_obj_t *s_diag_vals[6]; /* 0:STFT, 1:LTFT, 2:IAT, 3:LOAD, 4:TPS, 5:MAP */
static lv_obj_t *s_diag_bars[6];

/* Screen 3: DTC Alerts */
static lv_obj_t *s_dtc_title_lbl;
static lv_obj_t *s_dtc_pill_stored;
static lv_obj_t *s_lbl_dtc_stored;
static lv_obj_t *s_dtc_pill_pending;
static lv_obj_t *s_lbl_dtc_pending;
static lv_obj_t *s_dtc_rows[OBD_TELEMETRY_MAX_DTCS];
static lv_obj_t *s_lbl_dtc_code[OBD_TELEMETRY_MAX_DTCS];
static lv_obj_t *s_lbl_dtc_desc[OBD_TELEMETRY_MAX_DTCS];
static lv_obj_t *s_dtc_empty_card;
static lv_obj_t *s_lbl_dtc_empty;
static lv_obj_t *s_dtc_btn_wizard;
static lv_obj_t *s_lbl_dtc_wizard;
static lv_obj_t *s_dtc_btn_clear;
static lv_obj_t *s_lbl_dtc_clear;
static lv_obj_t *s_dtc_confirm_bar;
static lv_obj_t *s_lbl_dtc_confirm;

/* Screen 4: Cylinder Misfire SOP Wizard */
static lv_obj_t *s_wiz_title_lbl;
static lv_obj_t *s_wiz_step_pill;
static lv_obj_t *s_lbl_wiz_step;
static lv_obj_t *s_wiz_card;
static lv_obj_t *s_lbl_wiz_headline;
static lv_obj_t *s_lbl_wiz_body;
static lv_obj_t *s_wiz_strip;
static lv_obj_t *s_lbl_wiz_strip;
static lv_obj_t *s_wiz_btn_primary;
static lv_obj_t *s_lbl_wiz_primary;
static lv_obj_t *s_wiz_btn_exit;
static lv_obj_t *s_lbl_wiz_exit;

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

static lv_obj_t *create_card(lv_obj_t *parent,
                             lv_coord_t x,
                             lv_coord_t y,
                             lv_coord_t w,
                             lv_coord_t h,
                             lv_coord_t radius) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(card, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(card, radius, LV_PART_MAIN);
    lv_obj_set_style_pad_all(card, 6, LV_PART_MAIN);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    return card;
}

static lv_obj_t *create_pill(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
    lv_obj_t *pill = lv_obj_create(parent);
    lv_obj_set_pos(pill, x, y);
    lv_obj_set_size(pill, w, h);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(pill, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_pad_all(pill, 0, LV_PART_MAIN);
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
    return pill;
}

static lv_color_t rpm_segment_color(size_t idx, const ui_theme_palette_t *t) {
    if (idx < RPM_GREEN_END) {
        return lv_color_hex(t->green);
    }
    if (idx < RPM_AMBER_END) {
        return lv_color_hex(t->accent);
    }
    if (idx < RPM_COPPER_END) {
        return lv_color_hex(t->copper);
    }
    return lv_color_hex(t->red);
}

static int32_t clamp_pct(float val, float min_v, float max_v) {
    if (max_v <= min_v) {
        return 0;
    }
    float ratio = (val - min_v) / (max_v - min_v);
    if (ratio < 0.0f) {
        ratio = 0.0f;
    } else if (ratio > 1.0f) {
        ratio = 1.0f;
    }
    return (int32_t)(ratio * 100.0f + 0.5f);
}

/* Differential LVGL setters: skip redraw/invalidation when value is unchanged */
static void set_label_if_changed(lv_obj_t *label, const char *text) {
    const char *cur = lv_label_get_text(label);
    if (cur == NULL || strcmp(cur, text) != 0) {
        lv_label_set_text(label, text);
    }
}

static void set_arc_if_changed(lv_obj_t *arc, int32_t val) {
    if (lv_arc_get_value(arc) != val) {
        lv_arc_set_value(arc, val);
    }
}

static void set_bar_if_changed(lv_obj_t *bar, int32_t val) {
    if (lv_bar_get_value(bar) != val) {
        lv_bar_set_value(bar, val, LV_ANIM_OFF);
    }
}

static void build_driving_screen(void) {
    lv_obj_t *scr = create_base_screen();
    s_screens[UI_SCREEN_DRIVING] = scr;

    /* Status dot (top-right) */
    s_link_dot = create_rect(scr, 307, 4, 7, 7);
    lv_obj_set_style_radius(s_link_dot, LV_RADIUS_CIRCLE, LV_PART_MAIN);

    /* Redline marker strip over 5.5k-7k RPM */
    const lv_coord_t seg_start_x = 8;
    const lv_coord_t seg_w = 8;
    const lv_coord_t seg_step = 11;
    const lv_coord_t red_x = (lv_coord_t)(seg_start_x + (RPM_AMBER_END * seg_step));
    const lv_coord_t red_w = (lv_coord_t)(((RPM_SEG_COUNT - RPM_AMBER_END) * seg_step) - 3);
    s_redline_strip = create_rect(scr, red_x, 7, red_w, 3);
    lv_obj_set_style_radius(s_redline_strip, 2, LV_PART_MAIN);

    /* 28 rounded RPM segments */
    for (size_t i = 0U; i < RPM_SEG_COUNT; ++i) {
        s_rpm_segs[i] = create_rect(scr, (lv_coord_t)(seg_start_x + (i * seg_step)), 13, seg_w, 22);
        lv_obj_set_style_radius(s_rpm_segs[i], 3, LV_PART_MAIN);
        s_rpm_seg_lit[i] = false;
    }

    /* RPM scale labels '1'..'7' */
    for (size_t k = 0U; k < 7U; ++k) {
        char num[2] = {(char)('1' + k), '\0'};
        s_rpm_scale_lbls[k] = lv_label_create(scr);
        lv_label_set_text(s_rpm_scale_lbls[k], num);
        lv_obj_set_style_text_font(s_rpm_scale_lbls[k], &lv_font_montserrat_12, LV_PART_MAIN);
        const lv_coord_t lx = (lv_coord_t)(seg_start_x + (((k + 1U) * 4U - 1U) * seg_step));
        lv_obj_set_pos(s_rpm_scale_lbls[k], lx, 37);
    }

    /* Left top card: COOLANT */
    s_drv_cards[0] = create_card(scr, 8, 56, 96, 84, 10);
    s_drv_titles[0] = lv_label_create(s_drv_cards[0]);
    lv_label_set_text(s_drv_titles[0], "COOLANT");
    lv_obj_set_style_text_font(s_drv_titles[0], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_drv_titles[0], LV_ALIGN_TOP_LEFT, 0, 0);

    s_lbl_coolant = lv_label_create(s_drv_cards[0]);
    lv_label_set_text(s_lbl_coolant, "--°C");
    lv_obj_set_style_text_font(s_lbl_coolant, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_align(s_lbl_coolant, LV_ALIGN_LEFT_MID, 0, 2);

    s_lbl_coolant_pk = lv_label_create(s_drv_cards[0]);
    lv_label_set_text(s_lbl_coolant_pk, "PK --°C");
    lv_obj_set_style_text_font(s_lbl_coolant_pk, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_lbl_coolant_pk, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    /* Left bottom card: VOLT */
    s_drv_cards[1] = create_card(scr, 8, 148, 96, 84, 10);
    s_drv_titles[1] = lv_label_create(s_drv_cards[1]);
    lv_label_set_text(s_drv_titles[1], "VOLT");
    lv_obj_set_style_text_font(s_drv_titles[1], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_drv_titles[1], LV_ALIGN_TOP_LEFT, 0, 0);

    s_lbl_volt = lv_label_create(s_drv_cards[1]);
    lv_label_set_text(s_lbl_volt, "--.-V");
    lv_obj_set_style_text_font(s_lbl_volt, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_align(s_lbl_volt, LV_ALIGN_LEFT_MID, 0, 2);

    s_lbl_volt_sub = lv_label_create(s_drv_cards[1]);
    lv_label_set_text(s_lbl_volt_sub, "NOMINAL");
    lv_obj_set_style_text_font(s_lbl_volt_sub, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_lbl_volt_sub, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    /* Center: Framed Gear Arc + Digit + Speed */
    s_drv_titles[4] = lv_label_create(scr);
    lv_label_set_text(s_drv_titles[4], "GEAR");
    lv_obj_set_style_text_font(s_drv_titles[4], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_drv_titles[4], LV_ALIGN_TOP_MID, 0, 62);

    s_gear_arc = lv_arc_create(scr);
    lv_obj_set_size(s_gear_arc, 98, 98);
    lv_obj_align(s_gear_arc, LV_ALIGN_CENTER, 0, 22);
    lv_arc_set_bg_angles(s_gear_arc, 135, 405);
    lv_arc_set_range(s_gear_arc, 0, 100);
    lv_arc_set_value(s_gear_arc, 0);
    lv_obj_remove_style(s_gear_arc, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(s_gear_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_gear_arc, 5, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_gear_arc, 5, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_gear_arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(s_gear_arc, true, LV_PART_INDICATOR);

    s_lbl_gear = lv_label_create(scr);
    lv_label_set_text(s_lbl_gear, "N");
    lv_obj_set_style_text_font(s_lbl_gear, &lv_font_montserrat_48, LV_PART_MAIN);
    lv_obj_align(s_lbl_gear, LV_ALIGN_CENTER, 0, 22);

    s_lbl_speed = lv_label_create(scr);
    lv_label_set_text(s_lbl_speed, "0 km/h");
    lv_obj_set_style_text_font(s_lbl_speed, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(s_lbl_speed, LV_ALIGN_BOTTOM_MID, 0, -14);

    /* Right top card: BOOST BAR */
    s_drv_cards[2] = create_card(scr, 216, 56, 96, 84, 10);
    s_drv_titles[2] = lv_label_create(s_drv_cards[2]);
    lv_label_set_text(s_drv_titles[2], "BOOST");
    lv_obj_set_style_text_font(s_drv_titles[2], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_drv_titles[2], LV_ALIGN_TOP_LEFT, 0, 0);

    s_lbl_boost = lv_label_create(s_drv_cards[2]);
    lv_label_set_text(s_lbl_boost, "+0.0");
    lv_obj_set_style_text_font(s_lbl_boost, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_align(s_lbl_boost, LV_ALIGN_LEFT_MID, 0, 2);

    s_lbl_boost_pk = lv_label_create(s_drv_cards[2]);
    lv_label_set_text(s_lbl_boost_pk, "PK +0.0");
    lv_obj_set_style_text_font(s_lbl_boost_pk, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_lbl_boost_pk, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    /* Right bottom card: RPM */
    s_drv_cards[3] = create_card(scr, 216, 148, 96, 84, 10);
    s_drv_titles[3] = lv_label_create(s_drv_cards[3]);
    lv_label_set_text(s_drv_titles[3], "RPM");
    lv_obj_set_style_text_font(s_drv_titles[3], &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_drv_titles[3], LV_ALIGN_TOP_LEFT, 0, 0);

    s_lbl_rpm = lv_label_create(s_drv_cards[3]);
    lv_label_set_text(s_lbl_rpm, "0");
    lv_obj_set_style_text_font(s_lbl_rpm, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_align(s_lbl_rpm, LV_ALIGN_LEFT_MID, 0, 2);

    s_lbl_rpm_pk = lv_label_create(s_drv_cards[3]);
    lv_label_set_text(s_lbl_rpm_pk, "PK 0");
    lv_obj_set_style_text_font(s_lbl_rpm_pk, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_lbl_rpm_pk, LV_ALIGN_BOTTOM_LEFT, 0, 0);
}

static void build_diagnostics_screen(void) {
    static const char *TITLES[6] = {"STFT", "LTFT", "IAT", "LOAD", "TPS", "MAP"};
    static const lv_coord_t XS[6] = {10, 164, 10, 164, 10, 164};
    static const lv_coord_t YS[6] = {38, 38, 104, 104, 170, 170};

    lv_obj_t *scr = create_base_screen();
    s_screens[UI_SCREEN_DIAGNOSTICS] = scr;

    s_diag_title_lbl = lv_label_create(scr);
    lv_label_set_text(s_diag_title_lbl, "DIAGNOSTICS");
    lv_obj_set_style_text_font(s_diag_title_lbl, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_pos(s_diag_title_lbl, 12, 10);

    s_diag_pill = create_pill(scr, 170, 7, 140, 22);
    s_diag_pill_lbl = lv_label_create(s_diag_pill);
    lv_label_set_text(s_diag_pill_lbl, "NOMINAL");
    lv_obj_set_style_text_font(s_diag_pill_lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_diag_pill_lbl);

    for (size_t i = 0U; i < 6U; ++i) {
        s_diag_cards[i] = create_card(scr, XS[i], YS[i], 146, 60, 10);

        s_diag_titles[i] = lv_label_create(s_diag_cards[i]);
        lv_label_set_text(s_diag_titles[i], TITLES[i]);
        lv_obj_set_style_text_font(s_diag_titles[i], &lv_font_montserrat_12, LV_PART_MAIN);
        lv_obj_align(s_diag_titles[i], LV_ALIGN_TOP_LEFT, 2, 0);

        s_diag_vals[i] = lv_label_create(s_diag_cards[i]);
        lv_label_set_text(s_diag_vals[i], "--");
        lv_obj_set_style_text_font(s_diag_vals[i], &lv_font_montserrat_20, LV_PART_MAIN);
        lv_obj_align(s_diag_vals[i], LV_ALIGN_TOP_RIGHT, -2, 6);

        s_diag_bars[i] = lv_bar_create(s_diag_cards[i]);
        lv_obj_set_size(s_diag_bars[i], 130, 5);
        lv_obj_align(s_diag_bars[i], LV_ALIGN_BOTTOM_MID, 0, -1);
        lv_bar_set_range(s_diag_bars[i], 0, 100);
        lv_bar_set_value(s_diag_bars[i], 0, LV_ANIM_OFF);
        lv_obj_set_style_radius(s_diag_bars[i], 3, LV_PART_MAIN);
        lv_obj_set_style_radius(s_diag_bars[i], 3, LV_PART_INDICATOR);
    }
}

static void build_dtc_screen(void) {
    lv_obj_t *scr = create_base_screen();
    s_screens[UI_SCREEN_DTC_ALERTS] = scr;

    s_dtc_title_lbl = lv_label_create(scr);
    lv_label_set_text(s_dtc_title_lbl, "DTC ALERTS");
    lv_obj_set_style_text_font(s_dtc_title_lbl, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_pos(s_dtc_title_lbl, 12, 11);

    s_dtc_pill_stored = create_pill(scr, 134, 8, 84, 22);
    s_lbl_dtc_stored = lv_label_create(s_dtc_pill_stored);
    lv_label_set_text(s_lbl_dtc_stored, "0 STORED");
    lv_obj_set_style_text_font(s_lbl_dtc_stored, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_stored);

    s_dtc_pill_pending = create_pill(scr, 224, 8, 86, 22);
    s_lbl_dtc_pending = lv_label_create(s_dtc_pill_pending);
    lv_label_set_text(s_lbl_dtc_pending, "0 PEND");
    lv_obj_set_style_text_font(s_lbl_dtc_pending, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_pending);

    for (size_t i = 0U; i < OBD_TELEMETRY_MAX_DTCS; ++i) {
        const lv_coord_t y = (lv_coord_t)(40 + (i * 37));
        s_dtc_rows[i] = create_card(scr, 10, y, 300, 33, 9);
        lv_obj_set_style_pad_hor(s_dtc_rows[i], 8, LV_PART_MAIN);
        lv_obj_set_style_pad_ver(s_dtc_rows[i], 4, LV_PART_MAIN);

        s_lbl_dtc_code[i] = lv_label_create(s_dtc_rows[i]);
        lv_obj_set_style_text_font(s_lbl_dtc_code[i], &lv_font_montserrat_14, LV_PART_MAIN);
        lv_obj_align(s_lbl_dtc_code[i], LV_ALIGN_LEFT_MID, 0, 0);

        s_lbl_dtc_desc[i] = lv_label_create(s_dtc_rows[i]);
        lv_obj_set_style_text_font(s_lbl_dtc_desc[i], &lv_font_montserrat_12, LV_PART_MAIN);
        lv_label_set_long_mode(s_lbl_dtc_desc[i], LV_LABEL_LONG_DOT);
        lv_obj_set_width(s_lbl_dtc_desc[i], 216);
        lv_obj_align(s_lbl_dtc_desc[i], LV_ALIGN_LEFT_MID, 68, 0);
        lv_obj_add_flag(s_dtc_rows[i], LV_OBJ_FLAG_HIDDEN);
    }

    s_dtc_empty_card = create_card(scr, 24, 86, 272, 64, 12);
    s_lbl_dtc_empty = lv_label_create(s_dtc_empty_card);
    lv_label_set_text(s_lbl_dtc_empty, "All engine systems nominal.");
    lv_obj_set_style_text_font(s_lbl_dtc_empty, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_empty);

    /* Footer: two action pills + hidden full-width clear confirm bar */
    s_dtc_btn_wizard = create_card(scr, 10, 196, 154, 34, 10);
    lv_obj_set_style_pad_all(s_dtc_btn_wizard, 0, LV_PART_MAIN);
    s_lbl_dtc_wizard = lv_label_create(s_dtc_btn_wizard);
    lv_label_set_text(s_lbl_dtc_wizard, "[PRESS] SOP WIZARD");
    lv_obj_set_style_text_font(s_lbl_dtc_wizard, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_wizard);

    s_dtc_btn_clear = create_card(scr, 170, 196, 140, 34, 10);
    lv_obj_set_style_pad_all(s_dtc_btn_clear, 0, LV_PART_MAIN);
    s_lbl_dtc_clear = lv_label_create(s_dtc_btn_clear);
    lv_label_set_text(s_lbl_dtc_clear, "[HOLD] CLEAR DTCs");
    lv_obj_set_style_text_font(s_lbl_dtc_clear, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_clear);

    s_dtc_confirm_bar = create_card(scr, 10, 196, 300, 34, 10);
    lv_obj_set_style_pad_all(s_dtc_confirm_bar, 0, LV_PART_MAIN);
    s_lbl_dtc_confirm = lv_label_create(s_dtc_confirm_bar);
    lv_label_set_text(s_lbl_dtc_confirm, "HOLD AGAIN TO CONFIRM CLEAR");
    lv_obj_set_style_text_font(s_lbl_dtc_confirm, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_dtc_confirm);
    lv_obj_add_flag(s_dtc_confirm_bar, LV_OBJ_FLAG_HIDDEN);
}

static void build_wizard_screen(void) {
    lv_obj_t *scr = create_base_screen();
    s_wizard_screen = scr;

    s_wiz_title_lbl = lv_label_create(scr);
    lv_label_set_text(s_wiz_title_lbl, "CYLINDER SOP");
    lv_obj_set_style_text_font(s_wiz_title_lbl, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_pos(s_wiz_title_lbl, 12, 11);

    s_wiz_step_pill = create_pill(scr, 196, 8, 114, 22);
    s_lbl_wiz_step = lv_label_create(s_wiz_step_pill);
    lv_label_set_text(s_lbl_wiz_step, "STEP 1 / 5");
    lv_obj_set_style_text_font(s_lbl_wiz_step, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_wiz_step);

    s_wiz_card = create_card(scr, 10, 38, 300, 150, 12);
    lv_obj_set_style_pad_all(s_wiz_card, 10, LV_PART_MAIN);

    s_lbl_wiz_headline = lv_label_create(s_wiz_card);
    lv_label_set_text(s_lbl_wiz_headline, "BASELINE SCAN");
    lv_obj_set_style_text_font(s_lbl_wiz_headline, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(s_lbl_wiz_headline, LV_ALIGN_TOP_LEFT, 0, 0);

    s_lbl_wiz_body = lv_label_create(s_wiz_card);
    lv_label_set_long_mode(s_lbl_wiz_body, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_lbl_wiz_body, 276);
    lv_obj_set_style_text_font(s_lbl_wiz_body, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_align(s_lbl_wiz_body, LV_ALIGN_TOP_LEFT, 0, 24);

    s_wiz_strip = create_card(s_wiz_card, 0, 94, 278, 34, 8);
    lv_obj_set_style_pad_all(s_wiz_strip, 0, LV_PART_MAIN);
    s_lbl_wiz_strip = lv_label_create(s_wiz_strip);
    lv_obj_set_style_text_font(s_lbl_wiz_strip, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_wiz_strip);

    s_wiz_btn_primary = create_card(scr, 10, 196, 186, 34, 10);
    lv_obj_set_style_pad_all(s_wiz_btn_primary, 0, LV_PART_MAIN);
    s_lbl_wiz_primary = lv_label_create(s_wiz_btn_primary);
    lv_label_set_text(s_lbl_wiz_primary, "[PRESS] NEXT");
    lv_obj_set_style_text_font(s_lbl_wiz_primary, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_wiz_primary);

    s_wiz_btn_exit = create_card(scr, 202, 196, 108, 34, 10);
    lv_obj_set_style_pad_all(s_wiz_btn_exit, 0, LV_PART_MAIN);
    s_lbl_wiz_exit = lv_label_create(s_wiz_btn_exit);
    lv_label_set_text(s_lbl_wiz_exit, "[HOLD] EXIT");
    lv_obj_set_style_text_font(s_lbl_wiz_exit, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(s_lbl_wiz_exit);
}

static void apply_theme(ui_theme_mode_t mode) {
    const ui_theme_palette_t *t = ui_theme_get(mode);
    s_theme_initialized = true;
    s_applied_theme = mode;

    const lv_color_t bg = lv_color_hex(t->bg);
    const lv_color_t card = lv_color_hex(t->card);
    const lv_color_t elev = lv_color_hex(t->card_elev);
    const lv_color_t div = lv_color_hex(t->divider);
    const lv_color_t txt = lv_color_hex(t->text);
    const lv_color_t muted = lv_color_hex(t->muted);
    const lv_color_t accent = lv_color_hex(t->accent);
    const lv_color_t copper = lv_color_hex(t->copper);
    const lv_color_t green = lv_color_hex(t->green);
    const lv_color_t red = lv_color_hex(t->red);
    const lv_color_t seg_off = lv_color_hex(t->seg_off);

    for (size_t s = 0U; s < UI_SCREEN_COUNT; ++s) {
        lv_obj_set_style_bg_color(s_screens[s], bg, LV_PART_MAIN);
    }
    lv_obj_set_style_bg_color(s_wizard_screen, bg, LV_PART_MAIN);

    /* Screen 1 */
    lv_obj_set_style_bg_color(s_redline_strip, copper, LV_PART_MAIN);
    for (size_t i = 0U; i < RPM_SEG_COUNT; ++i) {
        lv_obj_set_style_bg_color(s_rpm_segs[i],
                                  s_rpm_seg_lit[i] ? rpm_segment_color(i, t) : seg_off,
                                  LV_PART_MAIN);
    }
    for (size_t k = 0U; k < 7U; ++k) {
        lv_obj_set_style_text_color(s_rpm_scale_lbls[k], muted, LV_PART_MAIN);
    }
    for (size_t c = 0U; c < 4U; ++c) {
        lv_obj_set_style_bg_color(s_drv_cards[c], card, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_drv_cards[c], div, LV_PART_MAIN);
    }
    for (size_t d = 0U; d < 5U; ++d) {
        lv_obj_set_style_text_color(s_drv_titles[d], muted, LV_PART_MAIN);
    }
    lv_obj_set_style_arc_color(s_gear_arc, div, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_gear_arc, copper, LV_PART_INDICATOR);
    lv_obj_set_style_text_color(s_lbl_gear, accent, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_speed, muted, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_coolant, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_coolant_pk, muted, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_volt, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_volt_sub, green, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_boost, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_boost_pk, copper, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_rpm, txt, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_rpm_pk, muted, LV_PART_MAIN);

    /* Screen 2 */
    lv_obj_set_style_text_color(s_diag_title_lbl, txt, LV_PART_MAIN);
    for (size_t i = 0U; i < 6U; ++i) {
        lv_obj_set_style_bg_color(s_diag_cards[i], card, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[i], div, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_diag_titles[i], muted, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_diag_vals[i], txt, LV_PART_MAIN);
        lv_obj_set_style_bg_color(s_diag_bars[i], seg_off, LV_PART_MAIN);
        lv_obj_set_style_bg_color(s_diag_bars[i], green, LV_PART_INDICATOR);
    }

    /* Screen 3 */
    lv_obj_set_style_text_color(s_dtc_title_lbl, txt, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_dtc_empty_card, card, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_dtc_empty_card, div, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_dtc_empty, green, LV_PART_MAIN);
    for (size_t i = 0U; i < OBD_TELEMETRY_MAX_DTCS; ++i) {
        lv_obj_set_style_bg_color(s_dtc_rows[i], card, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_dtc_rows[i], div, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_lbl_dtc_code[i], red, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_lbl_dtc_desc[i], txt, LV_PART_MAIN);
    }
    lv_obj_set_style_bg_color(s_dtc_btn_wizard, elev, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_dtc_btn_wizard, copper, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_dtc_wizard, copper, LV_PART_MAIN);

    lv_obj_set_style_bg_color(s_dtc_btn_clear, card, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_dtc_btn_clear, div, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_dtc_clear, muted, LV_PART_MAIN);

    lv_obj_set_style_bg_color(s_dtc_confirm_bar, red, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_dtc_confirm_bar, red, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_dtc_confirm, lv_color_hex(0xFFFFFFU), LV_PART_MAIN);

    /* Screen 4: Wizard */
    lv_obj_set_style_text_color(s_wiz_title_lbl, txt, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_wiz_card, card, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_wiz_card, div, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_wiz_body, txt, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_wiz_strip, elev, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_wiz_strip, div, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_wiz_strip, accent, LV_PART_MAIN);

    lv_obj_set_style_bg_color(s_wiz_btn_primary, elev, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_wiz_btn_primary, copper, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_wiz_primary, copper, LV_PART_MAIN);

    lv_obj_set_style_bg_color(s_wiz_btn_exit, card, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_wiz_btn_exit, div, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_wiz_exit, muted, LV_PART_MAIN);
}

static void render_wizard_screen(const obd_telemetry_snapshot_t *snap,
                                 const ui_misfire_wizard_t *wiz,
                                 const ui_theme_palette_t *t) {
    char buf[192];

    const uint8_t step_num = ui_misfire_wizard_step_number(wiz);
    if (wiz->step == UI_WIZ_RESULT) {
        lv_label_set_text(s_lbl_wiz_step, "VERDICT");
    } else {
        (void)snprintf(buf, sizeof(buf), "STEP %u / 5", (unsigned)step_num);
        lv_label_set_text(s_lbl_wiz_step, buf);
    }

    /* Default pill & headline styling (overridden per state/verdict) */
    lv_obj_set_style_bg_color(s_wiz_step_pill, lv_color_hex(t->amber_surface), LV_PART_MAIN);
    lv_obj_set_style_border_color(s_wiz_step_pill, lv_color_hex(t->copper), LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_wiz_step, lv_color_hex(t->copper), LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_wiz_headline, lv_color_hex(t->copper), LV_PART_MAIN);
    lv_obj_set_style_text_color(s_lbl_wiz_strip, lv_color_hex(t->accent), LV_PART_MAIN);

    switch (wiz->step) {
        case UI_WIZ_BASELINE:
            (void)snprintf(buf, sizeof(buf), "MISFIRE ON CYL %u (%s)",
                           (unsigned)wiz->target_cyl, wiz->trigger_code);
            lv_label_set_text(s_lbl_wiz_headline, buf);
            lv_label_set_text(s_lbl_wiz_body,
                              "Target cylinder locked. Turn knob to choose a healthy neighbor "
                              "cylinder for the swap test, then press to begin.");
            (void)snprintf(buf, sizeof(buf), "TARGET: CYL %u   <->   SWAP: < CYL %u >",
                           (unsigned)wiz->target_cyl, (unsigned)wiz->swap_cyl);
            lv_label_set_text(s_lbl_wiz_strip, buf);
            lv_label_set_text(s_lbl_wiz_primary, "[TURN] CYL | [PRESS] NEXT");
            break;

        case UI_WIZ_SWAP_COILS:
            lv_label_set_text(s_lbl_wiz_headline, "SWAP IGNITION COILS");
            lv_label_set_text(s_lbl_wiz_body,
                              "SAFETY: Turn engine OFF and let it cool.\n"
                              "Swap ignition coils between the two cylinders below. "
                              "Press when ready to clear DTCs.");
            (void)snprintf(buf, sizeof(buf), "SWAP COIL:   CYL %u   <--->   CYL %u",
                           (unsigned)wiz->target_cyl, (unsigned)wiz->swap_cyl);
            lv_label_set_text(s_lbl_wiz_strip, buf);
            lv_label_set_text(s_lbl_wiz_primary, "[PRESS] CLEAR & NEXT");
            break;

        case UI_WIZ_COIL_RUN_ENGINE:
            lv_label_set_text(s_lbl_wiz_headline, "START ENGINE & RE-TEST");
            if (wiz->last_scan_empty) {
                (void)snprintf(buf, sizeof(buf),
                               "Scan #%u: no misfire yet. Keep engine running 1 min "
                               "at idle/light load, then press to scan again.",
                               (unsigned)wiz->scan_attempts);
                lv_label_set_text(s_lbl_wiz_body, buf);
            } else {
                lv_label_set_text(s_lbl_wiz_body,
                                  "Mode 04 DTC clear sent. Start engine and run 2-3 min "
                                  "at idle/light load until shake returns, then press to scan.");
            }
            (void)snprintf(buf, sizeof(buf), "RPM: %.0f   STFT: %+.1f%%   LTFT: %+.1f%%",
                           snap->rpm, snap->stft_pct, snap->ltft_pct);
            lv_label_set_text(s_lbl_wiz_strip, buf);
            lv_label_set_text(s_lbl_wiz_primary, "[PRESS] SCAN DTCs");
            break;

        case UI_WIZ_SWAP_PLUGS:
            lv_label_set_text(s_lbl_wiz_headline, "COIL OK - SWAP SPARK PLUGS");
            lv_obj_set_style_text_color(s_lbl_wiz_headline, lv_color_hex(t->accent), LV_PART_MAIN);
            lv_label_set_text(s_lbl_wiz_body,
                              "Misfire stayed on target cyl (coil is OK).\n"
                              "Engine OFF & cool. Return coils, then swap spark plugs "
                              "between the cylinders below.");
            (void)snprintf(buf, sizeof(buf), "SWAP PLUG:   CYL %u   <--->   CYL %u",
                           (unsigned)wiz->target_cyl, (unsigned)wiz->swap_cyl);
            lv_label_set_text(s_lbl_wiz_strip, buf);
            lv_label_set_text(s_lbl_wiz_primary, "[PRESS] CLEAR & NEXT");
            break;

        case UI_WIZ_PLUG_RUN_ENGINE:
            lv_label_set_text(s_lbl_wiz_headline, "START ENGINE & VERIFY PLUG");
            if (wiz->last_scan_empty) {
                (void)snprintf(buf, sizeof(buf),
                               "Scan #%u: no misfire yet. Run engine 1 more min "
                               "at idle/light load, then press to scan again.",
                               (unsigned)wiz->scan_attempts);
                lv_label_set_text(s_lbl_wiz_body, buf);
            } else {
                lv_label_set_text(s_lbl_wiz_body,
                                  "Mode 04 DTC clear sent. Start engine and run 2-3 min "
                                  "until misfire returns, then press to scan.");
            }
            (void)snprintf(buf, sizeof(buf), "RPM: %.0f   STFT: %+.1f%%   LTFT: %+.1f%%",
                           snap->rpm, snap->stft_pct, snap->ltft_pct);
            lv_label_set_text(s_lbl_wiz_strip, buf);
            lv_label_set_text(s_lbl_wiz_primary, "[PRESS] SCAN DTCs");
            break;

        case UI_WIZ_RESULT:
            lv_label_set_text(s_lbl_wiz_primary, "[PRESS] RESCAN");
            switch (wiz->verdict) {
                case UI_WIZ_VERDICT_COIL_CIRCUIT:
                    lv_obj_set_style_bg_color(s_wiz_step_pill, lv_color_hex(t->red_surface), LV_PART_MAIN);
                    lv_obj_set_style_border_color(s_wiz_step_pill, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_step, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_headline, lv_color_hex(t->red), LV_PART_MAIN);
                    (void)snprintf(buf, sizeof(buf), "COIL CIRCUIT FAULT (%s)", wiz->trigger_code);
                    lv_label_set_text(s_lbl_wiz_headline, buf);
                    (void)snprintf(buf, sizeof(buf),
                                   "Electrical fault detected on Cylinder %u ignition coil circuit. "
                                   "Inspect connector pins, harness wiring, and coil resistance.",
                                   (unsigned)wiz->target_cyl);
                    lv_label_set_text(s_lbl_wiz_body, buf);
                    (void)snprintf(buf, sizeof(buf), "ACTION: CHECK CYL %u COIL & HARNESS",
                                   (unsigned)wiz->target_cyl);
                    lv_label_set_text(s_lbl_wiz_strip, buf);
                    break;

                case UI_WIZ_VERDICT_FAULTY_COIL:
                    lv_obj_set_style_bg_color(s_wiz_step_pill, lv_color_hex(t->red_surface), LV_PART_MAIN);
                    lv_obj_set_style_border_color(s_wiz_step_pill, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_step, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_headline, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_label_set_text(s_lbl_wiz_headline, "FAULTY IGNITION COIL");
                    (void)snprintf(buf, sizeof(buf),
                                   "Misfire moved from Cyl %u to Cyl %u after swapping coils. "
                                   "The ignition coil originally on Cyl %u has failed.",
                                   (unsigned)wiz->target_cyl,
                                   (unsigned)wiz->swap_cyl,
                                   (unsigned)wiz->target_cyl);
                    lv_label_set_text(s_lbl_wiz_body, buf);
                    (void)snprintf(buf, sizeof(buf), "ACTION: REPLACE COIL (NOW ON CYL %u)",
                                   (unsigned)wiz->swap_cyl);
                    lv_label_set_text(s_lbl_wiz_strip, buf);
                    break;

                case UI_WIZ_VERDICT_FAULTY_PLUG:
                    lv_obj_set_style_bg_color(s_wiz_step_pill, lv_color_hex(t->amber_surface), LV_PART_MAIN);
                    lv_obj_set_style_border_color(s_wiz_step_pill, lv_color_hex(t->copper), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_step, lv_color_hex(t->copper), LV_PART_MAIN);
                    lv_label_set_text(s_lbl_wiz_headline, "FAULTY SPARK PLUG");
                    (void)snprintf(buf, sizeof(buf),
                                   "Misfire moved from Cyl %u to Cyl %u after swapping spark plugs. "
                                   "Replace the spark plug originally from Cyl %u (full set advised).",
                                   (unsigned)wiz->target_cyl,
                                   (unsigned)wiz->swap_cyl,
                                   (unsigned)wiz->target_cyl);
                    lv_label_set_text(s_lbl_wiz_body, buf);
                    (void)snprintf(buf, sizeof(buf), "ACTION: REPLACE SPARK PLUG (SET)");
                    lv_label_set_text(s_lbl_wiz_strip, buf);
                    break;

                case UI_WIZ_VERDICT_INJECTOR_OR_MECH:
                    lv_obj_set_style_bg_color(s_wiz_step_pill, lv_color_hex(t->red_surface), LV_PART_MAIN);
                    lv_obj_set_style_border_color(s_wiz_step_pill, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_step, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_headline, lv_color_hex(t->red), LV_PART_MAIN);
                    lv_label_set_text(s_lbl_wiz_headline, "INJECTOR / MECHANICAL FAULT");
                    if (wiz->injector_dtc_present) {
                        (void)snprintf(buf, sizeof(buf),
                                       "Coil & plug OK. P020%u ALSO ACTIVE! Strong evidence of "
                                       "Cyl %u fuel injector fault. Check injector & wiring.",
                                       (unsigned)wiz->target_cyl, (unsigned)wiz->target_cyl);
                        lv_label_set_text(s_lbl_wiz_body, buf);
                        (void)snprintf(buf, sizeof(buf), "ACTION: TEST CYL %u INJECTOR (P020%u)",
                                       (unsigned)wiz->target_cyl, (unsigned)wiz->target_cyl);
                    } else {
                        (void)snprintf(buf, sizeof(buf),
                                       "Both coil & plug OK, misfire stayed on Cyl %u. "
                                       "Suspect Cyl %u fuel injector or low compression / valve.",
                                       (unsigned)wiz->target_cyl, (unsigned)wiz->target_cyl);
                        lv_label_set_text(s_lbl_wiz_body, buf);
                        (void)snprintf(buf, sizeof(buf), "ACTION: CHECK INJECTOR & COMPRESSION");
                    }
                    lv_label_set_text(s_lbl_wiz_strip, buf);
                    break;

                case UI_WIZ_VERDICT_RANDOM_MISFIRE:
                    lv_label_set_text(s_lbl_wiz_headline, "RANDOM MISFIRE (P0300)");
                    lv_label_set_text(s_lbl_wiz_body,
                                      "Multi-cylinder misfire is rarely a single coil. Check "
                                      "vacuum leaks, fuel pressure, MAF, or O2 sensors first.");
                    (void)snprintf(buf, sizeof(buf), "STFT: %+.1f%%  LTFT: %+.1f%%  SUM: %+.1f%%",
                                   snap->stft_pct, snap->ltft_pct, snap->stft_pct + snap->ltft_pct);
                    lv_label_set_text(s_lbl_wiz_strip, buf);
                    break;

                case UI_WIZ_VERDICT_NO_MISFIRE:
                default:
                    lv_obj_set_style_bg_color(s_wiz_step_pill, lv_color_hex(t->green_surface), LV_PART_MAIN);
                    lv_obj_set_style_border_color(s_wiz_step_pill, lv_color_hex(t->green), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_step, lv_color_hex(t->green), LV_PART_MAIN);
                    lv_obj_set_style_text_color(s_lbl_wiz_headline, lv_color_hex(t->green), LV_PART_MAIN);
                    lv_label_set_text(s_lbl_wiz_headline, "NO MISFIRE DTCs DETECTED");
                    lv_label_set_text(s_lbl_wiz_body,
                                      "No P030x or P035x codes found in Mode 03 or Mode 07. "
                                      "Press to re-scan or hold to return to DTC screen.");
                    (void)snprintf(buf, sizeof(buf), "RPM: %.0f   STFT: %+.1f%%   LTFT: %+.1f%%",
                                   snap->rpm, snap->stft_pct, snap->ltft_pct);
                    lv_label_set_text(s_lbl_wiz_strip, buf);
                    lv_obj_set_style_text_color(s_lbl_wiz_strip, lv_color_hex(t->green), LV_PART_MAIN);
                    break;
            }
            break;

        case UI_WIZ_INACTIVE:
        default:
            break;
    }
}

void ui_screens_init(void) {
    build_driving_screen();
    build_diagnostics_screen();
    build_dtc_screen();
    build_wizard_screen();
    apply_theme(UI_THEME_NIGHT);
    s_loaded_screen = UI_SCREEN_DRIVING;
    s_wizard_loaded = false;
    lv_scr_load(s_screens[UI_SCREEN_DRIVING]);
}

void ui_screens_render(const obd_telemetry_snapshot_t *snap, const ui_state_t *state) {
    if (snap == NULL || state == NULL) {
        return;
    }

    if (!s_theme_initialized || state->theme_mode != s_applied_theme) {
        apply_theme(state->theme_mode);
    }

    const ui_theme_palette_t *t = ui_theme_get(state->theme_mode);

    /* Wizard overlay takes precedence when active */
    if (ui_misfire_wizard_is_active(&state->wizard)) {
        if (!s_wizard_loaded) {
            s_wizard_loaded = true;
            lv_scr_load(s_wizard_screen);
        }
        render_wizard_screen(snap, &state->wizard, t);
        return;
    }

    if (s_wizard_loaded ||
        (state->active_screen < UI_SCREEN_COUNT && state->active_screen != s_loaded_screen)) {
        s_wizard_loaded = false;
        s_loaded_screen = (state->active_screen < UI_SCREEN_COUNT)
                              ? state->active_screen
                              : UI_SCREEN_DRIVING;
        lv_scr_load(s_screens[s_loaded_screen]);
    }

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

        set_arc_if_changed(s_gear_arc, clamp_pct(clamped_rpm, 0.0f, RPM_MAX_VALUE));

        const bool coolant_warn = (snap->alert_flags & OBD_ALERT_COOLANT_HIGH) != 0U;
        lv_obj_set_style_text_color(s_lbl_coolant,
                                    lv_color_hex(coolant_warn ? t->red : t->text),
                                    LV_PART_MAIN);
        lv_obj_set_style_border_color(s_drv_cards[0],
                                      lv_color_hex(coolant_warn ? t->red : t->divider),
                                      LV_PART_MAIN);
        (void)snprintf(buf, sizeof(buf), "%.0f°C", snap->coolant_c);
        set_label_if_changed(s_lbl_coolant, buf);

        const bool volt_warn = (snap->alert_flags & OBD_ALERT_VOLT_LOW) != 0U;
        lv_obj_set_style_text_color(s_lbl_volt,
                                    lv_color_hex(volt_warn ? t->red : t->text),
                                    LV_PART_MAIN);
        lv_obj_set_style_border_color(s_drv_cards[1],
                                      lv_color_hex(volt_warn ? t->red : t->divider),
                                      LV_PART_MAIN);
        set_label_if_changed(s_lbl_volt_sub, volt_warn ? "LOW BATT" : "NOMINAL");
        lv_obj_set_style_text_color(s_lbl_volt_sub,
                                    lv_color_hex(volt_warn ? t->red : t->green),
                                    LV_PART_MAIN);
        (void)snprintf(buf, sizeof(buf), "%.1fV", snap->voltage_v);
        set_label_if_changed(s_lbl_volt, buf);

        if (snap->gear >= 1U && snap->gear <= 6U) {
            (void)snprintf(buf, sizeof(buf), "%u", (unsigned)snap->gear);
        } else {
            (void)snprintf(buf, sizeof(buf), "N");
        }
        set_label_if_changed(s_lbl_gear, buf);

        (void)snprintf(buf, sizeof(buf), "%.0f km/h", snap->speed_kmh);
        set_label_if_changed(s_lbl_speed, buf);

        (void)snprintf(buf, sizeof(buf), "%+.1f", snap->boost_bar);
        set_label_if_changed(s_lbl_boost, buf);

        (void)snprintf(buf, sizeof(buf), "%.0f", snap->rpm);
        set_label_if_changed(s_lbl_rpm, buf);

        if (state->peaks.initialized) {
            (void)snprintf(buf, sizeof(buf), "PK %.0f°C", state->peaks.max_coolant_c);
            set_label_if_changed(s_lbl_coolant_pk, buf);
            (void)snprintf(buf, sizeof(buf), "PK %+.1f", state->peaks.max_boost_bar);
            set_label_if_changed(s_lbl_boost_pk, buf);
            (void)snprintf(buf, sizeof(buf), "PK %.0f", state->peaks.max_rpm);
            set_label_if_changed(s_lbl_rpm_pk, buf);
        } else {
            set_label_if_changed(s_lbl_coolant_pk, "PK --°C");
            set_label_if_changed(s_lbl_boost_pk, "PK --");
            set_label_if_changed(s_lbl_rpm_pk, "PK --");
        }
    } else if (state->active_screen == UI_SCREEN_DIAGNOSTICS) {
        const bool trim_warn = (snap->alert_flags & OBD_ALERT_FUEL_TRIM_HIGH) != 0U;
        const bool iat_warn = (snap->alert_flags & OBD_ALERT_IAT_HIGH) != 0U;

        if (trim_warn && iat_warn) {
            set_label_if_changed(s_diag_pill_lbl, "TRIM + IAT WARN");
            lv_obj_set_style_bg_color(s_diag_pill, lv_color_hex(t->red_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_diag_pill, lv_color_hex(t->red), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_diag_pill_lbl, lv_color_hex(t->red), LV_PART_MAIN);
        } else if (trim_warn) {
            set_label_if_changed(s_diag_pill_lbl, "FUEL TRIM WARN");
            lv_obj_set_style_bg_color(s_diag_pill, lv_color_hex(t->red_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_diag_pill, lv_color_hex(t->red), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_diag_pill_lbl, lv_color_hex(t->red), LV_PART_MAIN);
        } else if (iat_warn) {
            set_label_if_changed(s_diag_pill_lbl, "IAT HIGH");
            lv_obj_set_style_bg_color(s_diag_pill, lv_color_hex(t->amber_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_diag_pill, lv_color_hex(t->accent), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_diag_pill_lbl, lv_color_hex(t->accent), LV_PART_MAIN);
        } else {
            set_label_if_changed(s_diag_pill_lbl, "NOMINAL");
            lv_obj_set_style_bg_color(s_diag_pill, lv_color_hex(t->green_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_diag_pill, lv_color_hex(t->green), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_diag_pill_lbl, lv_color_hex(t->green), LV_PART_MAIN);
        }

        const lv_color_t trim_col = lv_color_hex(trim_warn ? t->red : t->text);
        const lv_color_t trim_bdr = lv_color_hex(trim_warn ? t->red : t->divider);
        const lv_color_t trim_bar = lv_color_hex(trim_warn ? t->red : t->green);
        lv_obj_set_style_text_color(s_diag_vals[0], trim_col, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[0], trim_bdr, LV_PART_MAIN);
        lv_obj_set_style_bg_color(s_diag_bars[0], trim_bar, LV_PART_INDICATOR);
        lv_obj_set_style_text_color(s_diag_vals[1], trim_col, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[1], trim_bdr, LV_PART_MAIN);
        lv_obj_set_style_bg_color(s_diag_bars[1], trim_bar, LV_PART_INDICATOR);

        const lv_color_t iat_col = lv_color_hex(iat_warn ? t->copper : t->text);
        const lv_color_t iat_bdr = lv_color_hex(iat_warn ? t->copper : t->divider);
        const lv_color_t iat_bar = lv_color_hex(iat_warn ? t->copper : t->accent);
        lv_obj_set_style_text_color(s_diag_vals[2], iat_col, LV_PART_MAIN);
        lv_obj_set_style_border_color(s_diag_cards[2], iat_bdr, LV_PART_MAIN);
        lv_obj_set_style_bg_color(s_diag_bars[2], iat_bar, LV_PART_INDICATOR);

        lv_obj_set_style_bg_color(s_diag_bars[3], lv_color_hex(t->accent), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(s_diag_bars[4], lv_color_hex(t->copper), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(s_diag_bars[5], lv_color_hex(t->green), LV_PART_INDICATOR);

        (void)snprintf(buf, sizeof(buf), "%+.1f%%", snap->stft_pct);
        set_label_if_changed(s_diag_vals[0], buf);
        set_bar_if_changed(s_diag_bars[0], clamp_pct(snap->stft_pct, -25.0f, 25.0f));

        (void)snprintf(buf, sizeof(buf), "%+.1f%%", snap->ltft_pct);
        set_label_if_changed(s_diag_vals[1], buf);
        set_bar_if_changed(s_diag_bars[1], clamp_pct(snap->ltft_pct, -25.0f, 25.0f));

        (void)snprintf(buf, sizeof(buf), "%.0f°C", snap->intake_c);
        set_label_if_changed(s_diag_vals[2], buf);
        set_bar_if_changed(s_diag_bars[2], clamp_pct(snap->intake_c, 0.0f, 100.0f));

        (void)snprintf(buf, sizeof(buf), "%.0f%%", snap->engine_load_pct);
        set_label_if_changed(s_diag_vals[3], buf);
        set_bar_if_changed(s_diag_bars[3], clamp_pct(snap->engine_load_pct, 0.0f, 100.0f));

        (void)snprintf(buf, sizeof(buf), "%.0f%%", snap->throttle_pct);
        set_label_if_changed(s_diag_vals[4], buf);
        set_bar_if_changed(s_diag_bars[4], clamp_pct(snap->throttle_pct, 0.0f, 100.0f));

        (void)snprintf(buf, sizeof(buf), "%.0f kPa", snap->map_kpa);
        set_label_if_changed(s_diag_vals[5], buf);
        set_bar_if_changed(s_diag_bars[5], clamp_pct(snap->map_kpa, 20.0f, 255.0f));
    } else if (state->active_screen == UI_SCREEN_DTC_ALERTS) {
        const size_t total_dtcs = snap->dtc_count + snap->pending_dtc_count;

        /* Stored pill */
        (void)snprintf(buf, sizeof(buf), "%u STORED", (unsigned)snap->dtc_count);
        set_label_if_changed(s_lbl_dtc_stored, buf);
        if (snap->dtc_count > 0U) {
            lv_obj_set_style_bg_color(s_dtc_pill_stored, lv_color_hex(t->red_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_dtc_pill_stored, lv_color_hex(t->red), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_lbl_dtc_stored, lv_color_hex(t->red), LV_PART_MAIN);
        } else {
            lv_obj_set_style_bg_color(s_dtc_pill_stored, lv_color_hex(t->green_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_dtc_pill_stored, lv_color_hex(t->green), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_lbl_dtc_stored, lv_color_hex(t->green), LV_PART_MAIN);
        }

        /* Pending pill */
        (void)snprintf(buf, sizeof(buf), "%u PEND", (unsigned)snap->pending_dtc_count);
        set_label_if_changed(s_lbl_dtc_pending, buf);
        if (snap->pending_dtc_count > 0U) {
            lv_obj_set_style_bg_color(s_dtc_pill_pending, lv_color_hex(t->amber_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_dtc_pill_pending, lv_color_hex(t->accent), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_lbl_dtc_pending, lv_color_hex(t->accent), LV_PART_MAIN);
        } else {
            lv_obj_set_style_bg_color(s_dtc_pill_pending, lv_color_hex(t->green_surface), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_dtc_pill_pending, lv_color_hex(t->green), LV_PART_MAIN);
            lv_obj_set_style_text_color(s_lbl_dtc_pending, lv_color_hex(t->green), LV_PART_MAIN);
        }

        if (total_dtcs == 0U) {
            lv_obj_clear_flag(s_dtc_empty_card, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_dtc_empty_card, LV_OBJ_FLAG_HIDDEN);
        }

        if (state->clear_state == UI_DTC_CLEAR_CONFIRM) {
            lv_obj_add_flag(s_dtc_btn_wizard, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_dtc_btn_clear, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(s_dtc_confirm_bar, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(s_dtc_btn_wizard, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(s_dtc_btn_clear, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(s_dtc_confirm_bar, LV_OBJ_FLAG_HIDDEN);

            const lv_color_t clr_col = (total_dtcs > 0U) ? lv_color_hex(t->red) : lv_color_hex(t->muted);
            const lv_color_t clr_bdr = (total_dtcs > 0U) ? lv_color_hex(t->red) : lv_color_hex(t->divider);
            lv_obj_set_style_border_color(s_dtc_btn_clear, clr_bdr, LV_PART_MAIN);
            lv_obj_set_style_text_color(s_lbl_dtc_clear, clr_col, LV_PART_MAIN);
        }

        size_t row = 0U;
        for (size_t i = 0U; i < snap->dtc_count && row < OBD_TELEMETRY_MAX_DTCS; ++i, ++row) {
            (void)snprintf(buf, sizeof(buf), "[%s]", snap->dtcs[i].code);
            set_label_if_changed(s_lbl_dtc_code[row], buf);
            lv_obj_set_style_text_color(s_lbl_dtc_code[row], lv_color_hex(t->red), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_dtc_rows[row], lv_color_hex(t->divider), LV_PART_MAIN);
            set_label_if_changed(s_lbl_dtc_desc[row], ui_dtc_lookup_description(snap->dtcs[i].code));
            lv_obj_clear_flag(s_dtc_rows[row], LV_OBJ_FLAG_HIDDEN);
        }
        for (size_t i = 0U; i < snap->pending_dtc_count && row < OBD_TELEMETRY_MAX_DTCS; ++i, ++row) {
            (void)snprintf(buf, sizeof(buf), "*%s", snap->pending_dtcs[i].code);
            set_label_if_changed(s_lbl_dtc_code[row], buf);
            lv_obj_set_style_text_color(s_lbl_dtc_code[row], lv_color_hex(t->accent), LV_PART_MAIN);
            lv_obj_set_style_border_color(s_dtc_rows[row], lv_color_hex(t->divider), LV_PART_MAIN);
            (void)snprintf(buf, sizeof(buf), "(PND) %s",
                           ui_dtc_lookup_description(snap->pending_dtcs[i].code));
            set_label_if_changed(s_lbl_dtc_desc[row], buf);
            lv_obj_clear_flag(s_dtc_rows[row], LV_OBJ_FLAG_HIDDEN);
        }
        for (; row < OBD_TELEMETRY_MAX_DTCS; ++row) {
            lv_obj_add_flag(s_dtc_rows[row], LV_OBJ_FLAG_HIDDEN);
        }
    }
}
