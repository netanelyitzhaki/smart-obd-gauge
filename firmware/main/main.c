#include "app_config.h"
#include "board_drivers.h"
#include "board_math.h"
#include "obd_telemetry.h"
#include "ui_display.h"
#include "ui_screens.h"
#include "ui_state.h"

#if APP_USE_MOCK_ECU
#include "obd_transport_mock.h"
#else
#include "obd_transport_twai.h"
#endif

#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "obd_gauge";

typedef enum {
    OBD_CMD_CLEAR_DTCS = 1,
    OBD_CMD_REFRESH_DTCS = 2
} obd_cmd_t;

static QueueHandle_t s_ui_mailbox = NULL;
static QueueHandle_t s_power_mailbox = NULL;
static QueueHandle_t s_obd_cmd_queue = NULL;

static void obd_poller_task(void *arg) {
    (void)arg;

    static obd_poller_t poller;
    obd_transport_t transport;

#if APP_USE_MOCK_ECU
    static obd_mock_ecu_t mock_ecu;
    obd_mock_ecu_init(&mock_ecu, &transport);
    uint32_t mock_tick = 0U;
    ESP_LOGI(TAG, "Transport initialized: MOCK ECU simulator");
#else
    static obd_twai_ctx_t twai_ctx;
    if (obd_twai_init(&twai_ctx, PIN_CAN_TX, PIN_CAN_RX, &transport) != OBD_TRANSPORT_OK) {
        ESP_LOGE(TAG, "Failed to initialize CAN TWAI driver");
        vTaskDelete(NULL);
    }
    ESP_LOGI(TAG, "Transport initialized: CAN TWAI (TX=%d, RX=%d)", PIN_CAN_TX, PIN_CAN_RX);
#endif

    const obd_poller_config_t cfg = obd_poller_default_config();
    (void)obd_poller_init(&poller, &transport, &cfg);
    (void)obd_poller_refresh_dtcs(&poller);

    TickType_t last_wake = xTaskGetTickCount();

    while (true) {
        obd_cmd_t cmd;
        if (xQueueReceive(s_obd_cmd_queue, &cmd, 0) == pdTRUE) {
            if (cmd == OBD_CMD_CLEAR_DTCS) {
                ESP_LOGW(TAG, "Mode 04 DTC clear requested -> sending to ECU");
                bool cleared = false;
                if (obd_poller_clear_dtcs(&poller, &cleared) == OBD_TELEM_OK && cleared) {
                    ESP_LOGI(TAG, "ECU confirmed DTCs cleared");
                }
            } else if (cmd == OBD_CMD_REFRESH_DTCS) {
                ESP_LOGI(TAG, "On-demand Mode 03 + Mode 07 DTC scan requested");
                (void)obd_poller_refresh_dtcs(&poller);
            }
        }

#if APP_USE_MOCK_ECU
        obd_mock_ecu_step(&mock_ecu, mock_tick++);
#endif
        (void)obd_poller_step(&poller);

        obd_telemetry_snapshot_t snap;
        if (obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK) {
            (void)xQueueOverwrite(s_ui_mailbox, &snap);
            (void)xQueueOverwrite(s_power_mailbox, &snap);
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TASK_POLLER_PERIOD_MS));
    }
}

static void ui_task(void *arg) {
    (void)arg;

    const ui_display_config_t disp_cfg = {
        .mosi_gpio = PIN_TFT_MOSI,
        .sclk_gpio = PIN_TFT_SCLK,
        .miso_gpio = PIN_TFT_MISO,
        .cs_gpio = PIN_TFT_CS,
        .dc_gpio = PIN_TFT_DC,
        .rst_gpio = PIN_TFT_RST,
        .bl_gpio = -1, /* Owned by board_backlight LEDC PWM */
        .lvgl_task_stack = TASK_UI_STACK,
        .lvgl_task_prio = TASK_UI_PRIO,
        .lvgl_task_core = TASK_UI_CORE
    };

    if (ui_display_init(&disp_cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize ILI9341 / LVGL display");
        vTaskDelete(NULL);
    }

    (void)board_backlight_init(PIN_TFT_BL_PWM, PIN_I2C_SDA, PIN_I2C_SCL);
    if (board_encoder_init(PIN_ENC_CLK, PIN_ENC_DT, PIN_ENC_SW) != ESP_OK) {
        ESP_LOGW(TAG, "KY-040 encoder init failed; continuing without physical input");
    }

    ui_state_t ui_state;
    ui_state_init(&ui_state);

    if (ui_display_lock(0)) {
        ui_screens_init();
        ui_display_unlock();
    }

    ESP_LOGI(TAG, "Motorsport LVGL UI + peripherals running on core %d", xPortGetCoreID());

    obd_telemetry_snapshot_t snap = {0};
    bool has_snap = false;
    bool lux_ema_init = false;
    float smooth_lux = 0.0f;
    TickType_t last_lux_tick = xTaskGetTickCount();
#if APP_USE_MOCK_ECU && APP_DEMO_AUTO_CYCLE_SCREENS
    TickType_t last_cycle = xTaskGetTickCount();
    bool manual_input_seen = false;
#endif

    while (true) {
        bool dirty = false;

        if (xQueueReceive(s_ui_mailbox, &snap, pdMS_TO_TICKS(20)) == pdTRUE) {
            has_snap = true;
            ui_state_update_peaks(&ui_state, snap.boost_bar, snap.coolant_c, snap.rpm);
            dirty = true;
        }

        /* Process KY-040 rotary encoder & button events */
        const board_input_event_t ev = board_encoder_poll();
        if (ev != BOARD_INPUT_NONE) {
#if APP_USE_MOCK_ECU && APP_DEMO_AUTO_CYCLE_SCREENS
            manual_input_seen = true;
#endif
            dirty = true;
            if (ui_misfire_wizard_is_active(&ui_state.wizard)) {
                ui_wizard_action_t act = UI_WIZ_ACT_NONE;
                if (ev == BOARD_INPUT_CW) {
                    ui_misfire_wizard_on_rotate(&ui_state.wizard, +1);
                } else if (ev == BOARD_INPUT_CCW) {
                    ui_misfire_wizard_on_rotate(&ui_state.wizard, -1);
                } else if (ev == BOARD_INPUT_SHORT_PRESS) {
                    act = ui_misfire_wizard_on_enter(&ui_state.wizard, &snap);
                } else if (ev == BOARD_INPUT_LONG_PRESS) {
                    act = ui_misfire_wizard_exit(&ui_state.wizard);
                }

                if (act == UI_WIZ_ACT_CLEAR_DTCS) {
                    const obd_cmd_t cmd = OBD_CMD_CLEAR_DTCS;
                    (void)xQueueSend(s_obd_cmd_queue, &cmd, 0);
                } else if (act == UI_WIZ_ACT_REFRESH_DTCS) {
                    const obd_cmd_t cmd = OBD_CMD_REFRESH_DTCS;
                    (void)xQueueSend(s_obd_cmd_queue, &cmd, 0);
                }
            } else if (ev == BOARD_INPUT_CW) {
                ui_state_next_screen(&ui_state);
            } else if (ev == BOARD_INPUT_CCW) {
                ui_state_prev_screen(&ui_state);
            } else if (ev == BOARD_INPUT_SHORT_PRESS) {
                if (ui_state.clear_state == UI_DTC_CLEAR_CONFIRM) {
                    ui_state_on_short_press(&ui_state);
                } else if (ui_state.active_screen == UI_SCREEN_DTC_ALERTS) {
                    const ui_wizard_action_t act =
                        ui_misfire_wizard_start(&ui_state.wizard, &snap);
                    if (act == UI_WIZ_ACT_REFRESH_DTCS) {
                        const obd_cmd_t cmd = OBD_CMD_REFRESH_DTCS;
                        (void)xQueueSend(s_obd_cmd_queue, &cmd, 0);
                    }
                } else {
                    ui_state_toggle_theme(&ui_state);
                }
            } else if (ev == BOARD_INPUT_LONG_PRESS) {
                if (ui_state.active_screen == UI_SCREEN_DRIVING) {
                    ui_state_reset_peaks(&ui_state);
                    ESP_LOGI(TAG, "Session peak values reset by user");
                } else if (ui_state_on_long_press(&ui_state, snap.dtc_count + snap.pending_dtc_count)) {
                    const obd_cmd_t cmd = OBD_CMD_CLEAR_DTCS;
                    (void)xQueueSend(s_obd_cmd_queue, &cmd, 0);
                }
            }
        }

        /* Poll BH1750 every 500ms for smooth auto-dimming & Day/Night switch */
        const TickType_t now = xTaskGetTickCount();
        if ((now - last_lux_tick) >= pdMS_TO_TICKS(500)) {
            last_lux_tick = now;
            float lux = 0.0f;
            if (board_backlight_read_lux(&lux)) {
                smooth_lux = board_ema_filter(smooth_lux, lux, 0.30f, lux_ema_init);
                lux_ema_init = true;
                board_backlight_set_percent(board_lux_to_brightness_pct(smooth_lux));

                const ui_theme_mode_t prev_theme = ui_state.theme_mode;
                if (ui_state_update_theme_from_lux(&ui_state, smooth_lux) != prev_theme) {
                    dirty = true;
                }
            }
        }

#if APP_USE_MOCK_ECU && APP_DEMO_AUTO_CYCLE_SCREENS
        if (!manual_input_seen && (now - last_cycle) >= pdMS_TO_TICKS(5000)) {
            ui_state_next_screen(&ui_state);
            if (ui_state.active_screen == UI_SCREEN_DRIVING) {
                ui_state_toggle_theme(&ui_state);
            }
            last_cycle = now;
            dirty = true;
        }
#endif

        if (dirty && has_snap && ui_display_lock(50)) {
            ui_screens_render(&snap, &ui_state);
            ui_display_unlock();
        }
    }
}

static void power_mgr_task(void *arg) {
    (void)arg;

    if (board_batt_adc_init(PIN_BATT_ADC, BATT_DIVIDER_R_TOP_OHM, BATT_DIVIDER_R_BOT_OHM) != ESP_OK) {
        ESP_LOGW(TAG, "Battery ADC init failed; relying on OBD link state only");
    }

    obd_telemetry_snapshot_t snap;
    bool sleep_logged = false;

    ESP_LOGI(TAG, "Power manager task started on core %d", xPortGetCoreID());

    while (true) {
        if (xQueueReceive(s_power_mailbox, &snap, pdMS_TO_TICKS(500)) == pdTRUE) {
            float adc_batt_v = 0.0f;
            const bool adc_ok = board_batt_adc_read_v(&adc_batt_v);
            const bool low_batt_sleep =
                adc_ok && (adc_batt_v >= BATT_PRESENT_MIN_V) && (adc_batt_v < BATT_LOW_SLEEP_CUTOFF_V);

            if (snap.link_state == OBD_LINK_ECU_ASLEEP || low_batt_sleep) {
                if (!sleep_logged) {
                    ESP_LOGW(TAG, "Sleep trigger (link=%d, adc_v=%.2fV) -> backlight OFF",
                             (int)snap.link_state, adc_batt_v);
                    board_backlight_set_enabled(false);
                    sleep_logged = true;
                }
#if APP_ENABLE_REAL_DEEP_SLEEP
                esp_sleep_enable_timer_wakeup(DEEP_SLEEP_WAKE_SEC * 1000000ULL);
                esp_deep_sleep_start();
#endif
            } else if (sleep_logged) {
                board_backlight_set_enabled(true);
                sleep_logged = false;
            }
        }
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Smart OBD-II Gauge booting...");

    s_ui_mailbox = xQueueCreate(1, sizeof(obd_telemetry_snapshot_t));
    s_power_mailbox = xQueueCreate(1, sizeof(obd_telemetry_snapshot_t));
    s_obd_cmd_queue = xQueueCreate(4, sizeof(obd_cmd_t));
    configASSERT(s_ui_mailbox != NULL && s_power_mailbox != NULL && s_obd_cmd_queue != NULL);

    xTaskCreatePinnedToCore(obd_poller_task,
                            "obd_poller",
                            TASK_POLLER_STACK,
                            NULL,
                            TASK_POLLER_PRIO,
                            NULL,
                            TASK_POLLER_CORE);

    xTaskCreatePinnedToCore(ui_task,
                            "ui_task",
                            4096,
                            NULL,
                            TASK_UI_PRIO - 1,
                            NULL,
                            TASK_UI_CORE);

    xTaskCreatePinnedToCore(power_mgr_task,
                            "power_mgr",
                            TASK_POWER_STACK,
                            NULL,
                            TASK_POWER_PRIO,
                            NULL,
                            TASK_POWER_CORE);
}
