#ifndef OBD_TELEMETRY_H
#define OBD_TELEMETRY_H

#include "obd_protocol.h"
#include "obd_transport.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OBD_TELEMETRY_MAX_DTCS 4U

/* Alert bitmask flags */
#define OBD_ALERT_NONE           0x00U
#define OBD_ALERT_COOLANT_HIGH   (1U << 0U)
#define OBD_ALERT_VOLT_LOW       (1U << 1U)
#define OBD_ALERT_DTC_ACTIVE     (1U << 2U)
#define OBD_ALERT_PENDING_DTC    (1U << 3U)
#define OBD_ALERT_FUEL_TRIM_HIGH (1U << 4U)
#define OBD_ALERT_IAT_HIGH       (1U << 5U)

typedef enum {
    OBD_TELEM_OK = 0,
    OBD_TELEM_ERR_NULL_ARG,
    OBD_TELEM_ERR_TRANSPORT,
    OBD_TELEM_ERR_PROTOCOL
} obd_telemetry_status_t;

typedef enum {
    OBD_LINK_CONNECTING = 0,
    OBD_LINK_ONLINE,
    OBD_LINK_ECU_ASLEEP
} obd_link_state_t;

typedef struct {
    uint32_t timeout_ms;
    uint32_t slow_poll_divider;
    uint32_t sleep_fail_threshold;
    float coolant_warn_c;
    float volt_low_warn_v;
    float baro_kpa;
    float fuel_trim_warn_pct;
    float iat_warn_c;
} obd_poller_config_t;

typedef struct {
    /* Screen 1: Driving */
    float rpm;
    float speed_kmh;
    uint8_t gear; /* 0 = N, 1..5 = Gear */
    float voltage_v;
    float coolant_c;
    float map_kpa;
    float boost_bar;

    /* Screen 2: Diagnostics */
    float stft_pct;
    float ltft_pct;
    float intake_c;
    float engine_load_pct;
    float throttle_pct;

    /* Screen 3: DTCs (Mode 03 Stored + Mode 07 Pending) */
    obd_dtc_t dtcs[OBD_TELEMETRY_MAX_DTCS];
    size_t dtc_count;
    obd_dtc_t pending_dtcs[OBD_TELEMETRY_MAX_DTCS];
    size_t pending_dtc_count;

    /* Status & Alerts */
    bool has_coolant;
    bool has_voltage;
    bool has_fuel_trim;
    bool has_intake;
    uint8_t alert_flags;
    obd_link_state_t link_state;
    uint32_t sample_seq;
} obd_telemetry_snapshot_t;

typedef struct {
    obd_transport_t *transport;
    obd_poller_config_t config;
    obd_telemetry_snapshot_t snapshot;
    uint32_t cycle_count;
    uint32_t consecutive_failed_cycles;
} obd_poller_t;

obd_poller_config_t obd_poller_default_config(void);

obd_telemetry_status_t obd_poller_init(obd_poller_t *poller,
                                       obd_transport_t *transport,
                                       const obd_poller_config_t *config);

obd_telemetry_status_t obd_poller_step(obd_poller_t *poller);

obd_telemetry_status_t obd_poller_refresh_dtcs(obd_poller_t *poller);

obd_telemetry_status_t obd_poller_clear_dtcs(obd_poller_t *poller, bool *out_cleared);

obd_telemetry_status_t obd_poller_get_snapshot(const obd_poller_t *poller,
                                               obd_telemetry_snapshot_t *out_snapshot);

bool obd_poller_should_sleep(const obd_poller_t *poller);

#endif /* OBD_TELEMETRY_H */