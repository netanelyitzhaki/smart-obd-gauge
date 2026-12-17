#include "app_config.h"
#include "obd_telemetry.h"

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

/* Two independent size-1 Mailboxes (xQueueOverwrite) so consumers never steal frames */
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

    obd_telemetry_snapshot_t snap;
    uint32_t last_printed_seq = 0U;

    ESP_LOGI(TAG, "UI task started on core %d (LVGL placeholder)", xPortGetCoreID());

    while (true) {
        if (xQueueReceive(s_ui_mailbox, &snap, pdMS_TO_TICKS(TASK_UI_PERIOD_MS)) == pdTRUE) {
            /* Log once every 10 samples (~1 Hz) until ILI9341 + LVGL is wired */
            if (snap.sample_seq != last_printed_seq && (snap.sample_seq % 10U) == 0U) {
                last_printed_seq = snap.sample_seq;
                ESP_LOGI(TAG,
                         "[UI] RPM=%.0f | Boost=%.2f BAR | Coolant=%.1f C | Volt=%.2f V | DTCs=%u | Alerts=0x%02X",
                         snap.rpm,
                         snap.boost_bar,
                         snap.coolant_c,
                         snap.voltage_v,
                         (unsigned)snap.dtc_count,
                         snap.alert_flags);
            }
        }
        /* Future step: lv_timer_handler() runs here every ~33 ms */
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
                    sleep_logged = true;
                }
#if APP_ENABLE_REAL_DEEP_SLEEP
                esp_sleep_enable_timer_wakeup(DEEP_SLEEP_WAKE_SEC * 1000000ULL);
                esp_deep_sleep_start();
#endif
            } else {
                sleep_logged = false;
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
                            TASK_UI_STACK,
                            NULL,
                            TASK_UI_PRIO,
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