#include "app_config.h"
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

static QueueHandle_t s_ui_mailbox = NULL;
static QueueHandle_t s_power_mailbox = NULL;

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
        .bl_gpio = PIN_TFT_BL_PWM,
        .lvgl_task_stack = TASK_UI_STACK,
        .lvgl_task_prio = TASK_UI_PRIO,
        .lvgl_task_core = TASK_UI_CORE
    };

    if (ui_display_init(&disp_cfg) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize ILI9341 / LVGL display");
        vTaskDelete(NULL);
    }

    ui_state_t ui_state;
    ui_state_init(&ui_state);

    if (ui_display_lock(0)) {
        ui_screens_init();
        ui_display_unlock();
    }

    ESP_LOGI(TAG, "Motorsport LVGL UI running on core %d", xPortGetCoreID());

    obd_telemetry_snapshot_t snap;
#if APP_USE_MOCK_ECU && APP_DEMO_AUTO_CYCLE_SCREENS
    TickType_t last_cycle = xTaskGetTickCount();
#endif

    while (true) {
        if (xQueueReceive(s_ui_mailbox, &snap, pdMS_TO_TICKS(100)) == pdTRUE) {
#if APP_USE_MOCK_ECU && APP_DEMO_AUTO_CYCLE_SCREENS
            if ((xTaskGetTickCount() - last_cycle) >= pdMS_TO_TICKS(5000)) {
                ui_state_next_screen(&ui_state);
                if (ui_state.active_screen == UI_SCREEN_DRIVING) {
                    ui_state_toggle_theme(&ui_state);
                }
                last_cycle = xTaskGetTickCount();
            }
#endif
            if (ui_display_lock(50)) {
                ui_screens_render(&snap, &ui_state);
                ui_display_unlock();
            }
        }
    }
}

static void power_mgr_task(void *arg) {
    (void)arg;

    obd_telemetry_snapshot_t snap;
    bool sleep_logged = false;

    ESP_LOGI(TAG, "Power manager task started on core %d", xPortGetCoreID());

    while (true) {
        if (xQueueReceive(s_power_mailbox, &snap, pdMS_TO_TICKS(500)) == pdTRUE) {
            if (snap.link_state == OBD_LINK_ECU_ASLEEP) {
                if (!sleep_logged) {
                    ESP_LOGW(TAG, "ECU asleep detected -> preparing Deep Sleep");
                    ui_display_set_backlight(false);
                    sleep_logged = true;
                }
#if APP_ENABLE_REAL_DEEP_SLEEP
                esp_sleep_enable_timer_wakeup(DEEP_SLEEP_WAKE_SEC * 1000000ULL);
                esp_deep_sleep_start();
#endif
            } else {
                if (sleep_logged) {
                    ui_display_set_backlight(true);
                    sleep_logged = false;
                }
            }
        }
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Smart OBD-II Gauge booting...");

    s_ui_mailbox = xQueueCreate(1, sizeof(obd_telemetry_snapshot_t));
    s_power_mailbox = xQueueCreate(1, sizeof(obd_telemetry_snapshot_t));
    configASSERT(s_ui_mailbox != NULL && s_power_mailbox != NULL);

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