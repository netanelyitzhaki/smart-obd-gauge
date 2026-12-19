#include "obd_transport_mock.h"

#define OBD_MOCK_ECU_RESP_ID  0x7E8U
#define OBD_MOCK_PADDING      0x55U

static uint8_t clamp_u8(float val) {
    if (val <= 0.0f) {
        return 0U;
    }
    if (val >= 255.0f) {
        return 255U;
    }
    return (uint8_t)(val + 0.5f);
}

static uint16_t clamp_u16(float val) {
    if (val <= 0.0f) {
        return 0U;
    }
    if (val >= 65535.0f) {
        return 65535U;
    }
    return (uint16_t)(val + 0.5f);
}

static void init_resp_frame(obd_can_frame_t *f) {
    f->id = OBD_MOCK_ECU_RESP_ID;
    f->dlc = OBD_CAN_MAX_DLC;
    for (size_t i = 0U; i < OBD_CAN_MAX_DLC; ++i) {
        f->data[i] = OBD_MOCK_PADDING;
    }
}

static void handle_mode01(obd_mock_ecu_t *ecu, uint8_t pid) {
    obd_can_frame_t resp;
    init_resp_frame(&resp);
    resp.data[1] = 0x41U;
    resp.data[2] = pid;

    switch ((obd_pid_t)pid) {
        case OBD_PID_ENGINE_LOAD:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8((ecu->engine_load_pct * 255.0f) / 100.0f);
            break;

        case OBD_PID_COOLANT_TEMP:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8(ecu->coolant_c + 40.0f);
            break;

        case OBD_PID_STFT_BANK1:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8(((ecu->stft_pct * 128.0f) / 100.0f) + 128.0f);
            break;

        case OBD_PID_LTFT_BANK1:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8(((ecu->ltft_pct * 128.0f) / 100.0f) + 128.0f);
            break;

        case OBD_PID_MAP_KPA:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8(ecu->map_kpa);
            break;

        case OBD_PID_ENGINE_RPM: {
            const uint16_t raw = clamp_u16(ecu->rpm * 4.0f);
            resp.data[0] = 0x04U;
            resp.data[3] = (uint8_t)(raw >> 8U);
            resp.data[4] = (uint8_t)(raw & 0xFFU);
            break;
        }
        case OBD_PID_VEHICLE_SPEED:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8(ecu->speed_kmh);
            break;
        
        case OBD_PID_INTAKE_TEMP:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8(ecu->intake_c + 40.0f);
            break;

        case OBD_PID_THROTTLE_POS:
            resp.data[0] = 0x03U;
            resp.data[3] = clamp_u8((ecu->throttle_pct * 255.0f) / 100.0f);
            break;

        case OBD_PID_MODULE_VOLT: {
            const uint16_t raw_mv = clamp_u16(ecu->voltage_v * 1000.0f);
            resp.data[0] = 0x04U;
            resp.data[3] = (uint8_t)(raw_mv >> 8U);
            resp.data[4] = (uint8_t)(raw_mv & 0xFFU);
            break;
        }

        default:
            /* Real ECUs stay silent on unsupported PIDs */
            ecu->has_pending_resp = false;
            return;
    }

    ecu->pending_resp = resp;
    ecu->has_pending_resp = true;
}

static void handle_mode03(obd_mock_ecu_t *ecu) {
    obd_can_frame_t resp;
    init_resp_frame(&resp);

    const size_t count = (ecu->dtc_count > OBD_MOCK_MAX_DTCS) ? OBD_MOCK_MAX_DTCS : ecu->dtc_count;
    resp.data[0] = (uint8_t)(2U + (2U * count));
    resp.data[1] = 0x43U;
    resp.data[2] = (uint8_t)count;

    for (size_t i = 0U; i < count; ++i) {
        resp.data[3U + (2U * i)] = ecu->dtc_bytes[i][0];
        resp.data[4U + (2U * i)] = ecu->dtc_bytes[i][1];
    }

    ecu->pending_resp = resp;
    ecu->has_pending_resp = true;
}

static void handle_mode04(obd_mock_ecu_t *ecu) {
    obd_can_frame_t resp;
    init_resp_frame(&resp);

    ecu->dtc_count = 0U;
    ecu->pending_dtc_count = 0U;
    resp.data[0] = 0x01U;
    resp.data[1] = 0x44U;

    ecu->pending_resp = resp;
    ecu->has_pending_resp = true;
}

static void handle_mode07(obd_mock_ecu_t *ecu) {
    obd_can_frame_t resp;
    init_resp_frame(&resp);

    const size_t count = (ecu->pending_dtc_count > OBD_MOCK_MAX_DTCS)
                             ? OBD_MOCK_MAX_DTCS
                             : ecu->pending_dtc_count;
    resp.data[0] = (uint8_t)(2U + (2U * count));
    resp.data[1] = 0x47U;
    resp.data[2] = (uint8_t)count;

    for (size_t i = 0U; i < count; ++i) {
        resp.data[3U + (2U * i)] = ecu->pending_dtc_bytes[i][0];
        resp.data[4U + (2U * i)] = ecu->pending_dtc_bytes[i][1];
    }

    ecu->pending_resp = resp;
    ecu->has_pending_resp = true;
}

static obd_transport_status_t mock_send(void *ctx, const obd_can_frame_t *frame, uint32_t timeout_ms) {
    (void)timeout_ms;

    if (ctx == NULL || frame == NULL) {
        return OBD_TRANSPORT_ERR_NULL_ARG;
    }

    obd_mock_ecu_t *ecu = (obd_mock_ecu_t *)ctx;
    ecu->has_pending_resp = false;

    if (!ecu->ecu_awake) {
        /* Ignition off: frame transmitted, but ECU is asleep and won't reply */
        return OBD_TRANSPORT_OK;
    }

    if (frame->id != OBD_CAN_REQ_ID || frame->dlc < 2U) {
        return OBD_TRANSPORT_OK;
    }

    const uint8_t pci_len = frame->data[0];
    const uint8_t mode = frame->data[1];

    if (mode == 0x01U && pci_len >= 2U && frame->dlc >= 3U) {
        handle_mode01(ecu, frame->data[2]);
    } else if (mode == 0x03U && pci_len >= 1U) {
        handle_mode03(ecu);
    } else if (mode == 0x04U && pci_len >= 1U) {
        handle_mode04(ecu);
    } else if (mode == 0x07U && pci_len >= 1U) {
        handle_mode07(ecu);
    }

    return OBD_TRANSPORT_OK;
}

static obd_transport_status_t mock_recv(void *ctx, obd_can_frame_t *out_frame, uint32_t timeout_ms) {
    (void)timeout_ms;

    if (ctx == NULL || out_frame == NULL) {
        return OBD_TRANSPORT_ERR_NULL_ARG;
    }

    obd_mock_ecu_t *ecu = (obd_mock_ecu_t *)ctx;
    if (!ecu->ecu_awake || !ecu->has_pending_resp) {
        return OBD_TRANSPORT_ERR_TIMEOUT;
    }

    *out_frame = ecu->pending_resp;
    ecu->has_pending_resp = false;
    return OBD_TRANSPORT_OK;
}

static const obd_transport_ops_t MOCK_OPS = {
    .send = mock_send,
    .recv = mock_recv
};

void obd_mock_ecu_init(obd_mock_ecu_t *ecu, obd_transport_t *out_transport) {
    if (ecu == NULL || out_transport == NULL) {
        return;
    }

    /* Defaults match the UI mockup baseline */
    ecu->coolant_c = 91.0f;
    ecu->map_kpa = 145.0f;
    ecu->rpm = 3200.0f;
    ecu->speed_kmh = 66.0f; /* 3200 / 66 ~= 48.5 RPM/(km/h) -> Gear 3 */
    ecu->intake_c = 34.0f;
    ecu->voltage_v = 14.2f;
    ecu->engine_load_pct = 42.0f;
    ecu->stft_pct = 1.5625f;
    ecu->ltft_pct = -0.78125f;
    ecu->throttle_pct = 28.0f;

    /* Default stored DTCs: P0171 and P0300 */
    ecu->dtc_bytes[0][0] = 0x01U;
    ecu->dtc_bytes[0][1] = 0x71U;
    ecu->dtc_bytes[1][0] = 0x03U;
    ecu->dtc_bytes[1][1] = 0x00U;
    ecu->dtc_count = 2U;

    /* Default pending DTC (Mode 07): P0302 (Cylinder 2 Misfire) */
    ecu->pending_dtc_bytes[0][0] = 0x03U;
    ecu->pending_dtc_bytes[0][1] = 0x02U;
    ecu->pending_dtc_count = 1U;

    ecu->ecu_awake = true;
    ecu->has_pending_resp = false;

    out_transport->ops = &MOCK_OPS;
    out_transport->ctx = ecu;
}

void obd_mock_ecu_step(obd_mock_ecu_t *ecu, uint32_t tick) {
    if (ecu == NULL) {
        return;
    }

    const uint32_t phase = tick % 20U;
    const uint32_t ramp = (phase <= 10U) ? phase : (20U - phase); /* 0..10..0 */

    ecu->rpm = 850.0f + ((float)ramp * 400.0f);          /* 850 .. 4850 RPM */
    ecu->speed_kmh = (float)ramp * 10.0f; /* 0..100 km/h -> steps through N, 1, 2, 3 */
    ecu->map_kpa = 35.0f + ((float)ramp * 18.0f);        /* 35 .. 215 kPa */
    ecu->throttle_pct = 12.0f + ((float)ramp * 7.5f);    /* 12% .. 87% */
    ecu->engine_load_pct = 20.0f + ((float)ramp * 7.0f); /* 20% .. 90% */
    ecu->coolant_c = 85.0f + ((float)ramp * 1.2f);       /* 85 .. 97 C */
}