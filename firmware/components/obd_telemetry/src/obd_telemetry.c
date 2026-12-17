#include "obd_telemetry.h"

#include <string.h>

static void evaluate_alerts(obd_poller_t *poller) {
    uint8_t flags = (uint8_t)OBD_ALERT_NONE;

    if (poller->snapshot.has_coolant &&
        poller->snapshot.coolant_c >= poller->config.coolant_warn_c) {
        flags |= (uint8_t)OBD_ALERT_COOLANT_HIGH;
    }

    if (poller->snapshot.has_voltage &&
        poller->snapshot.voltage_v <= poller->config.volt_low_warn_v) {
        flags |= (uint8_t)OBD_ALERT_VOLT_LOW;
    }

    if (poller->snapshot.dtc_count > 0U) {
        flags |= (uint8_t)OBD_ALERT_DTC_ACTIVE;
    }

    poller->snapshot.alert_flags = flags;
}

static bool poll_single_pid(obd_poller_t *poller, obd_pid_t pid) {
    obd_can_frame_t req;
    obd_can_frame_t resp;
    obd_pid_t resp_pid;
    float value = 0.0f;

    if (obd_build_pid_request(pid, &req) != OBD_OK) {
        return false;
    }

    if (obd_transport_transact(poller->transport, &req, &resp, poller->config.timeout_ms) != OBD_TRANSPORT_OK) {
        return false;
    }

    if (obd_decode_pid_response(&resp, &resp_pid, &value) != OBD_OK || resp_pid != pid) {
        return false;
    }

    switch (pid) {
        case OBD_PID_ENGINE_LOAD:
            poller->snapshot.engine_load_pct = value;
            break;
        case OBD_PID_COOLANT_TEMP:
            poller->snapshot.coolant_c = value;
            poller->snapshot.has_coolant = true;
            break;
        case OBD_PID_STFT_BANK1:
            poller->snapshot.stft_pct = value;
            break;
        case OBD_PID_LTFT_BANK1:
            poller->snapshot.ltft_pct = value;
            break;
        case OBD_PID_MAP_KPA:
            poller->snapshot.map_kpa = value;
            poller->snapshot.boost_bar = obd_map_to_boost_bar(value, poller->config.baro_kpa);
            break;
       case OBD_PID_ENGINE_RPM:
            poller->snapshot.rpm = value;
            poller->snapshot.gear = obd_estimate_gear(poller->snapshot.rpm, poller->snapshot.speed_kmh);
            break;
        case OBD_PID_VEHICLE_SPEED:
            poller->snapshot.speed_kmh = value;
            poller->snapshot.gear = obd_estimate_gear(poller->snapshot.rpm, poller->snapshot.speed_kmh);
            break;
        case OBD_PID_INTAKE_TEMP:
            poller->snapshot.intake_c = value;
            break;
        case OBD_PID_THROTTLE_POS:
            poller->snapshot.throttle_pct = value;
            break;
        case OBD_PID_MODULE_VOLT:
            poller->snapshot.voltage_v = value;
            poller->snapshot.has_voltage = true;
            break;
        default:
            return false;
    }

    return true;
}

obd_poller_config_t obd_poller_default_config(void) {
    obd_poller_config_t cfg;
    cfg.timeout_ms = 50U;
    cfg.slow_poll_divider = 4U;
    cfg.sleep_fail_threshold = 5U;
    cfg.coolant_warn_c = 105.0f;
    cfg.volt_low_warn_v = 12.6f;
    cfg.baro_kpa = OBD_STD_BARO_KPA;
    return cfg;
}

obd_telemetry_status_t obd_poller_init(obd_poller_t *poller,
                                       obd_transport_t *transport,
                                       const obd_poller_config_t *config) {
    if (poller == NULL || transport == NULL) {
        return OBD_TELEM_ERR_NULL_ARG;
    }

    (void)memset(poller, 0, sizeof(*poller));
    poller->transport = transport;
    poller->config = (config != NULL) ? *config : obd_poller_default_config();

    if (poller->config.slow_poll_divider == 0U) {
        poller->config.slow_poll_divider = 1U;
    }
    if (poller->config.sleep_fail_threshold == 0U) {
        poller->config.sleep_fail_threshold = 1U;
    }

    poller->snapshot.link_state = OBD_LINK_CONNECTING;
    return OBD_TELEM_OK;
}

obd_telemetry_status_t obd_poller_step(obd_poller_t *poller) {
    static const obd_pid_t FAST_PIDS[] = {
        OBD_PID_ENGINE_RPM,
        OBD_PID_VEHICLE_SPEED,
        OBD_PID_MAP_KPA,
        OBD_PID_THROTTLE_POS
    };
    static const obd_pid_t SLOW_PIDS[] = {
        OBD_PID_COOLANT_TEMP,
        OBD_PID_MODULE_VOLT,
        OBD_PID_ENGINE_LOAD,
        OBD_PID_STFT_BANK1,
        OBD_PID_LTFT_BANK1,
        OBD_PID_INTAKE_TEMP
    };

    if (poller == NULL || poller->transport == NULL) {
        return OBD_TELEM_ERR_NULL_ARG;
    }

    size_t ok_count = 0U;

    for (size_t i = 0U; i < (sizeof(FAST_PIDS) / sizeof(FAST_PIDS[0])); ++i) {
        if (poll_single_pid(poller, FAST_PIDS[i])) {
            ++ok_count;
        }
    }

    const uint32_t divider = (poller->config.slow_poll_divider == 0U) ? 1U : poller->config.slow_poll_divider;
    if ((poller->cycle_count % divider) == 0U) {
        for (size_t i = 0U; i < (sizeof(SLOW_PIDS) / sizeof(SLOW_PIDS[0])); ++i) {
            if (poll_single_pid(poller, SLOW_PIDS[i])) {
                ++ok_count;
            }
        }
    }

    ++poller->cycle_count;

    if (ok_count > 0U) {
        poller->consecutive_failed_cycles = 0U;
        poller->snapshot.link_state = OBD_LINK_ONLINE;
        ++poller->snapshot.sample_seq;
        evaluate_alerts(poller);
        return OBD_TELEM_OK;
    }

    ++poller->consecutive_failed_cycles;
    if (poller->consecutive_failed_cycles >= poller->config.sleep_fail_threshold) {
        poller->snapshot.link_state = OBD_LINK_ECU_ASLEEP;
    }
    return OBD_TELEM_ERR_TRANSPORT;
}

obd_telemetry_status_t obd_poller_refresh_dtcs(obd_poller_t *poller) {
    if (poller == NULL || poller->transport == NULL) {
        return OBD_TELEM_ERR_NULL_ARG;
    }

    obd_can_frame_t req;
    obd_can_frame_t resp;

    if (obd_build_mode03_request(&req) != OBD_OK) {
        return OBD_TELEM_ERR_PROTOCOL;
    }

    if (obd_transport_transact(poller->transport, &req, &resp, poller->config.timeout_ms) != OBD_TRANSPORT_OK) {
        return OBD_TELEM_ERR_TRANSPORT;
    }

    size_t count = 0U;
    obd_dtc_t temp_dtcs[OBD_TELEMETRY_MAX_DTCS];
    if (obd_decode_mode03_single_frame(&resp, temp_dtcs, OBD_TELEMETRY_MAX_DTCS, &count) != OBD_OK) {
        return OBD_TELEM_ERR_PROTOCOL;
    }

    for (size_t i = 0U; i < count; ++i) {
        poller->snapshot.dtcs[i] = temp_dtcs[i];
    }
    poller->snapshot.dtc_count = count;
    evaluate_alerts(poller);
    return OBD_TELEM_OK;
}

obd_telemetry_status_t obd_poller_clear_dtcs(obd_poller_t *poller, bool *out_cleared) {
    if (poller == NULL || poller->transport == NULL || out_cleared == NULL) {
        return OBD_TELEM_ERR_NULL_ARG;
    }

    *out_cleared = false;

    obd_can_frame_t req;
    obd_can_frame_t resp;

    if (obd_build_mode04_request(&req) != OBD_OK) {
        return OBD_TELEM_ERR_PROTOCOL;
    }

    if (obd_transport_transact(poller->transport, &req, &resp, poller->config.timeout_ms) != OBD_TRANSPORT_OK) {
        return OBD_TELEM_ERR_TRANSPORT;
    }

    if (obd_is_mode04_ack(&resp)) {
        poller->snapshot.dtc_count = 0U;
        *out_cleared = true;
        evaluate_alerts(poller);
        return OBD_TELEM_OK;
    }

    return OBD_TELEM_ERR_PROTOCOL;
}

obd_telemetry_status_t obd_poller_get_snapshot(const obd_poller_t *poller,
                                               obd_telemetry_snapshot_t *out_snapshot) {
    if (poller == NULL || out_snapshot == NULL) {
        return OBD_TELEM_ERR_NULL_ARG;
    }

    *out_snapshot = poller->snapshot;
    return OBD_TELEM_OK;
}

bool obd_poller_should_sleep(const obd_poller_t *poller) {
    if (poller == NULL) {
        return false;
    }
    return poller->snapshot.link_state == OBD_LINK_ECU_ASLEEP;
}