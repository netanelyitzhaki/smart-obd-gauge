#include "obd_transport_twai.h"

#include "driver/twai.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

#include <string.h>

static obd_transport_status_t twai_send(void *ctx,
                                        const obd_can_frame_t *frame,
                                        uint32_t timeout_ms) {
    (void)ctx;

    if (frame == NULL || frame->dlc > OBD_CAN_MAX_DLC) {
        return OBD_TRANSPORT_ERR_NULL_ARG;
    }

    twai_message_t msg;
    (void)memset(&msg, 0, sizeof(msg));
    msg.identifier = frame->id;
    msg.data_length_code = frame->dlc;
    msg.extd = 0; /* Standard 11-bit CAN ID (ISO 15765-4) */
    msg.rtr = 0;
    (void)memcpy(msg.data, frame->data, frame->dlc);

    const esp_err_t err = twai_transmit(&msg, pdMS_TO_TICKS(timeout_ms));
    if (err == ESP_OK) {
        return OBD_TRANSPORT_OK;
    }
    if (err == ESP_ERR_TIMEOUT) {
        return OBD_TRANSPORT_ERR_TIMEOUT;
    }
    if (err == ESP_ERR_INVALID_STATE) {
        return OBD_TRANSPORT_ERR_BUS_OFF;
    }
    return OBD_TRANSPORT_ERR_TX_FAILED;
}

static obd_transport_status_t twai_recv(void *ctx,
                                        obd_can_frame_t *out_frame,
                                        uint32_t timeout_ms) {
    (void)ctx;

    if (out_frame == NULL) {
        return OBD_TRANSPORT_ERR_NULL_ARG;
    }

    const int64_t deadline_us = esp_timer_get_time() + ((int64_t)timeout_ms * 1000LL);

    while (true) {
        const int64_t now_us = esp_timer_get_time();
        if (now_us >= deadline_us) {
            return OBD_TRANSPORT_ERR_TIMEOUT;
        }

        const uint32_t remaining_ms = (uint32_t)((deadline_us - now_us + 999LL) / 1000LL);
        twai_message_t msg;
        const esp_err_t err = twai_receive(&msg, pdMS_TO_TICKS(remaining_ms));

        if (err == ESP_ERR_TIMEOUT) {
            return OBD_TRANSPORT_ERR_TIMEOUT;
        }
        if (err != ESP_OK) {
            return OBD_TRANSPORT_ERR_BUS_OFF;
        }

        /* Ignore unrelated vehicle CAN traffic; keep only OBD-II ECU responses (0x7E8..0x7EF) */
        if (msg.extd != 0 || msg.rtr != 0 ||
            msg.identifier < OBD_CAN_RESP_MIN_ID ||
            msg.identifier > OBD_CAN_RESP_MAX_ID) {
            continue;
        }

        if (msg.data_length_code > OBD_CAN_MAX_DLC) {
            continue;
        }

        out_frame->id = msg.identifier;
        out_frame->dlc = msg.data_length_code;
        (void)memset(out_frame->data, 0, OBD_CAN_MAX_DLC);
        (void)memcpy(out_frame->data, msg.data, msg.data_length_code);
        return OBD_TRANSPORT_OK;
    }
}

static const obd_transport_ops_t TWAI_OPS = {
    .send = twai_send,
    .recv = twai_recv
};

obd_transport_status_t obd_twai_init(obd_twai_ctx_t *ctx,
                                     int tx_gpio,
                                     int rx_gpio,
                                     obd_transport_t *out_transport) {
    if (ctx == NULL || out_transport == NULL) {
        return OBD_TRANSPORT_ERR_NULL_ARG;
    }

    twai_general_config_t g_config =
        TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)tx_gpio, (gpio_num_t)rx_gpio, TWAI_MODE_NORMAL);
    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    if (twai_driver_install(&g_config, &t_config, &f_config) != ESP_OK) {
        return OBD_TRANSPORT_ERR_BUS_OFF;
    }

    if (twai_start() != ESP_OK) {
        (void)twai_driver_uninstall();
        return OBD_TRANSPORT_ERR_BUS_OFF;
    }

    ctx->tx_gpio = tx_gpio;
    ctx->rx_gpio = rx_gpio;
    ctx->initialized = true;

    out_transport->ops = &TWAI_OPS;
    out_transport->ctx = ctx;
    return OBD_TRANSPORT_OK;
}

void obd_twai_deinit(obd_twai_ctx_t *ctx) {
    if (ctx == NULL || !ctx->initialized) {
        return;
    }
    (void)twai_stop();
    (void)twai_driver_uninstall();
    ctx->initialized = false;
}