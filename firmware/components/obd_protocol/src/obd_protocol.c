#include "obd_protocol.h"

#define OBD_MODE_CURRENT_DATA  0x01U
#define OBD_MODE_STORED_DTCS   0x03U
#define OBD_MODE_CLEAR_DTCS    0x04U
#define OBD_MODE_PENDING_DTCS  0x07U

#define OBD_RESP_CURRENT_DATA  0x41U
#define OBD_RESP_STORED_DTCS   0x43U
#define OBD_RESP_CLEAR_DTCS    0x44U
#define OBD_RESP_PENDING_DTCS  0x47U

#define OBD_PADDING_BYTE       0x55U

static bool is_valid_response_id(uint32_t id) {
    return (id >= OBD_CAN_RESP_MIN_ID) && (id <= OBD_CAN_RESP_MAX_ID);
}

static obd_status_t build_mode_only_request(uint8_t mode, obd_can_frame_t *out_frame) {
    if (out_frame == NULL) {
        return OBD_ERR_NULL_ARG;
    }

    out_frame->id = OBD_CAN_REQ_ID;
    out_frame->dlc = OBD_CAN_MAX_DLC;
    out_frame->data[0] = 0x01U; /* ISO 15765-4 Single Frame, 1 payload byte */
    out_frame->data[1] = mode;
    for (size_t i = 2U; i < OBD_CAN_MAX_DLC; ++i) {
        out_frame->data[i] = OBD_PADDING_BYTE;
    }
    return OBD_OK;
}

obd_status_t obd_build_pid_request(obd_pid_t pid, obd_can_frame_t *out_frame) {
    if (out_frame == NULL) {
        return OBD_ERR_NULL_ARG;
    }

    out_frame->id = OBD_CAN_REQ_ID;
    out_frame->dlc = OBD_CAN_MAX_DLC;
    out_frame->data[0] = 0x02U; /* ISO 15765-4 Single Frame, 2 payload bytes */
    out_frame->data[1] = OBD_MODE_CURRENT_DATA;
    out_frame->data[2] = (uint8_t)pid;
    for (size_t i = 3U; i < OBD_CAN_MAX_DLC; ++i) {
        out_frame->data[i] = OBD_PADDING_BYTE;
    }
    return OBD_OK;
}

obd_status_t obd_build_mode03_request(obd_can_frame_t *out_frame) {
    return build_mode_only_request(OBD_MODE_STORED_DTCS, out_frame);
}

obd_status_t obd_build_mode04_request(obd_can_frame_t *out_frame) {
    return build_mode_only_request(OBD_MODE_CLEAR_DTCS, out_frame);
}

obd_status_t obd_build_mode07_request(obd_can_frame_t *out_frame) {
    return build_mode_only_request(OBD_MODE_PENDING_DTCS, out_frame);
}

obd_status_t obd_decode_pid_response(const obd_can_frame_t *frame,
                                     obd_pid_t *out_pid,
                                     float *out_value) {
    if (frame == NULL || out_pid == NULL || out_value == NULL) {
        return OBD_ERR_NULL_ARG;
    }

    if (!is_valid_response_id(frame->id) || frame->dlc > OBD_CAN_MAX_DLC) {
        return OBD_ERR_INVALID_FRAME;
    }

    const uint8_t pci_len = frame->data[0];
    if (pci_len < 3U || pci_len > 7U || (uint8_t)(pci_len + 1U) > frame->dlc) {
        return OBD_ERR_INVALID_FRAME;
    }

    if (frame->data[1] != OBD_RESP_CURRENT_DATA) {
        return OBD_ERR_INVALID_FRAME;
    }

    const uint8_t pid = frame->data[2];
    const uint8_t a = frame->data[3];

    switch ((obd_pid_t)pid) {
        case OBD_PID_ENGINE_LOAD:
        case OBD_PID_THROTTLE_POS:
            *out_value = ((float)a * 100.0f) / 255.0f;
            break;

        case OBD_PID_COOLANT_TEMP:
        case OBD_PID_INTAKE_TEMP:
            *out_value = (float)((int)a - 40);
            break;

        case OBD_PID_STFT_BANK1:
        case OBD_PID_LTFT_BANK1:
            *out_value = ((float)((int)a - 128) * 100.0f) / 128.0f;
            break;

       case OBD_PID_MAP_KPA:
        case OBD_PID_VEHICLE_SPEED:
            *out_value = (float)a;
            break;

        case OBD_PID_ENGINE_RPM: {
            if (pci_len < 4U) {
                return OBD_ERR_INVALID_FRAME;
            }
            const uint16_t raw = (uint16_t)(((uint16_t)a << 8U) | frame->data[4]);
            *out_value = (float)raw / 4.0f;
            break;
        }

        case OBD_PID_MODULE_VOLT: {
            if (pci_len < 4U) {
                return OBD_ERR_INVALID_FRAME;
            }
            const uint16_t raw_mv = (uint16_t)(((uint16_t)a << 8U) | frame->data[4]);
            *out_value = (float)raw_mv / 1000.0f;
            break;
        }

        default:
            return OBD_ERR_UNSUPPORTED_PID;
    }

    *out_pid = (obd_pid_t)pid;
    return OBD_OK;
}

obd_status_t obd_decode_dtc_bytes(uint8_t hi, uint8_t lo, obd_dtc_t *out_dtc) {
    static const char prefixes[4] = {'P', 'C', 'B', 'U'};
    static const char hex_chars[] = "0123456789ABCDEF";

    if (out_dtc == NULL) {
        return OBD_ERR_NULL_ARG;
    }

    out_dtc->code[0] = prefixes[(hi >> 6U) & 0x03U];
    out_dtc->code[1] = (char)('0' + ((hi >> 4U) & 0x03U));
    out_dtc->code[2] = hex_chars[hi & 0x0FU];
    out_dtc->code[3] = hex_chars[(lo >> 4U) & 0x0FU];
    out_dtc->code[4] = hex_chars[lo & 0x0FU];
    out_dtc->code[5] = '\0';
    return OBD_OK;
}

static obd_status_t decode_dtc_single_frame(const obd_can_frame_t *frame,
                                            uint8_t expected_resp_mode,
                                            obd_dtc_t *out_dtcs,
                                            size_t max_dtcs,
                                            size_t *out_count) {
    if (frame == NULL || out_count == NULL || (max_dtcs > 0U && out_dtcs == NULL)) {
        return OBD_ERR_NULL_ARG;
    }

    if (!is_valid_response_id(frame->id) || frame->dlc > OBD_CAN_MAX_DLC) {
        return OBD_ERR_INVALID_FRAME;
    }

    const uint8_t pci_len = frame->data[0];
    if (pci_len < 2U || pci_len > 7U || (uint8_t)(pci_len + 1U) > frame->dlc) {
        return OBD_ERR_INVALID_FRAME;
    }

    if (frame->data[1] != expected_resp_mode) {
        return OBD_ERR_INVALID_FRAME;
    }

    const uint8_t num_dtcs = frame->data[2];
    if ((uint16_t)(2U + 2U * (uint16_t)num_dtcs) > pci_len) {
        return OBD_ERR_INVALID_FRAME;
    }

    if (num_dtcs > max_dtcs) {
        return OBD_ERR_BUFFER_TOO_SMALL;
    }

    for (size_t i = 0U; i < num_dtcs; ++i) {
        const size_t offset = 3U + (2U * i);
        (void)obd_decode_dtc_bytes(frame->data[offset], frame->data[offset + 1U], &out_dtcs[i]);
    }

    *out_count = num_dtcs;
    return OBD_OK;
}

obd_status_t obd_decode_mode03_single_frame(const obd_can_frame_t *frame,
                                            obd_dtc_t *out_dtcs,
                                            size_t max_dtcs,
                                            size_t *out_count) {
    return decode_dtc_single_frame(frame, OBD_RESP_STORED_DTCS, out_dtcs, max_dtcs, out_count);
}

obd_status_t obd_decode_mode07_single_frame(const obd_can_frame_t *frame,
                                            obd_dtc_t *out_dtcs,
                                            size_t max_dtcs,
                                            size_t *out_count) {
    return decode_dtc_single_frame(frame, OBD_RESP_PENDING_DTCS, out_dtcs, max_dtcs, out_count);
}

bool obd_is_mode04_ack(const obd_can_frame_t *frame) {
    if (frame == NULL) {
        return false;
    }

    if (!is_valid_response_id(frame->id) || frame->dlc < 2U || frame->dlc > OBD_CAN_MAX_DLC) {
        return false;
    }

    const uint8_t pci_len = frame->data[0];
    if (pci_len < 1U || pci_len > 7U || (uint8_t)(pci_len + 1U) > frame->dlc) {
        return false;
    }

    return frame->data[1] == OBD_RESP_CLEAR_DTCS;
}

float obd_map_to_boost_bar(float map_kpa, float baro_kpa) {
    return (map_kpa - baro_kpa) / 100.0f;
}

uint8_t obd_estimate_gear(float rpm, float speed_kmh) {
    if (speed_kmh < 3.0f || rpm < 500.0f) {
        return 0U; /* Stopped or engine off -> Neutral */
    }

    const float ratio = rpm / speed_kmh; /* RPM per km/h */
    if (ratio > 190.0f || ratio < 20.0f) {
        return 0U; /* Clutch pressed / coasting in neutral */
    }
    if (ratio >= 98.0f) {
        return 1U;
    }
    if (ratio >= 59.0f) {
        return 2U;
    }
    if (ratio >= 41.0f) {
        return 3U;
    }
    if (ratio >= 31.5f) {
        return 4U;
    }
    return 5U;
}