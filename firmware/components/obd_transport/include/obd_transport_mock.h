#ifndef OBD_TRANSPORT_MOCK_H
#define OBD_TRANSPORT_MOCK_H

#include "obd_transport.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OBD_MOCK_MAX_DTCS 2U

typedef struct {
    /* Live simulated sensor values */
    float coolant_c;
    float map_kpa;
    float rpm;
    float speed_kmh;
    float intake_c;
    float voltage_v;
    float engine_load_pct;
    float stft_pct;
    float ltft_pct;
    float throttle_pct;

    /* Stored DTCs (Mode 03, raw 2-byte SAE J2012 pairs) */
    uint8_t dtc_bytes[OBD_MOCK_MAX_DTCS][2];
    size_t dtc_count;

    /* Pending DTCs (Mode 07, raw 2-byte SAE J2012 pairs) */
    uint8_t pending_dtc_bytes[OBD_MOCK_MAX_DTCS][2];
    size_t pending_dtc_count;

    /* Simulation state */
    bool ecu_awake;
    bool has_pending_resp;
    obd_can_frame_t pending_resp;
} obd_mock_ecu_t;

void obd_mock_ecu_init(obd_mock_ecu_t *ecu, obd_transport_t *out_transport);

void obd_mock_ecu_step(obd_mock_ecu_t *ecu, uint32_t tick);

#endif /* OBD_TRANSPORT_MOCK_H */