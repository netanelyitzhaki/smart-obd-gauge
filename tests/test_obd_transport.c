#include "obd_protocol.h"
#include "obd_transport.h"
#include "obd_transport_mock.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool float_near(float a, float b, float eps) {
    const float diff = a - b;
    return (diff >= -eps) && (diff <= eps);
}

static float query_pid(obd_transport_t *transport, obd_pid_t pid) {
    obd_can_frame_t req;
    obd_can_frame_t resp;
    obd_pid_t out_pid;
    float val = 0.0f;

    assert(obd_build_pid_request(pid, &req) == OBD_OK);
    assert(obd_transport_transact(transport, &req, &resp, 50U) == OBD_TRANSPORT_OK);
    assert(obd_decode_pid_response(&resp, &out_pid, &val) == OBD_OK);
    assert(out_pid == pid);
    return val;
}

static void test_mock_roundtrip_all_pids(void) {
    obd_mock_ecu_t ecu;
    obd_transport_t transport;
    obd_mock_ecu_init(&ecu, &transport);

    assert(float_near(query_pid(&transport, OBD_PID_COOLANT_TEMP), 91.0f, 0.01f));
    assert(float_near(query_pid(&transport, OBD_PID_MAP_KPA), 145.0f, 0.01f));
    assert(float_near(query_pid(&transport, OBD_PID_ENGINE_RPM), 3200.0f, 0.01f));
    assert(float_near(query_pid(&transport, OBD_PID_INTAKE_TEMP), 34.0f, 0.01f));
    assert(float_near(query_pid(&transport, OBD_PID_MODULE_VOLT), 14.2f, 0.005f));
    assert(float_near(query_pid(&transport, OBD_PID_ENGINE_LOAD), 42.0f, 0.5f));
    assert(float_near(query_pid(&transport, OBD_PID_STFT_BANK1), 1.5625f, 0.01f));
    assert(float_near(query_pid(&transport, OBD_PID_LTFT_BANK1), -0.78125f, 0.01f));
    assert(float_near(query_pid(&transport, OBD_PID_THROTTLE_POS), 28.0f, 0.5f));
}

static void test_mock_dtcs_and_clear_flow(void) {
    obd_mock_ecu_t ecu;
    obd_transport_t transport;
    obd_mock_ecu_init(&ecu, &transport);

    obd_can_frame_t req;
    obd_can_frame_t resp;
    obd_dtc_t dtcs[OBD_MOCK_MAX_DTCS];
    size_t count = 0U;

    /* 1. Read active DTCs (Mode 03) */
    assert(obd_build_mode03_request(&req) == OBD_OK);
    assert(obd_transport_transact(&transport, &req, &resp, 50U) == OBD_TRANSPORT_OK);
    assert(obd_decode_mode03_single_frame(&resp, dtcs, OBD_MOCK_MAX_DTCS, &count) == OBD_OK);
    assert(count == 2U);
    assert(strcmp(dtcs[0].code, "P0171") == 0);
    assert(strcmp(dtcs[1].code, "P0300") == 0);

    /* 2. Clear DTCs (Mode 04) and confirm 0x44 ACK */
    assert(obd_build_mode04_request(&req) == OBD_OK);
    assert(obd_transport_transact(&transport, &req, &resp, 50U) == OBD_TRANSPORT_OK);
    assert(obd_is_mode04_ack(&resp) == true);

    /* 3. Verify DTCs are now empty */
    assert(obd_build_mode03_request(&req) == OBD_OK);
    assert(obd_transport_transact(&transport, &req, &resp, 50U) == OBD_TRANSPORT_OK);
    assert(obd_decode_mode03_single_frame(&resp, dtcs, OBD_MOCK_MAX_DTCS, &count) == OBD_OK);
    assert(count == 0U);
}

static void test_mock_ecu_asleep_and_step(void) {
    obd_mock_ecu_t ecu;
    obd_transport_t transport;
    obd_mock_ecu_init(&ecu, &transport);

    /* Simulate acceleration ramp */
    obd_mock_ecu_step(&ecu, 0U);
    assert(float_near(query_pid(&transport, OBD_PID_ENGINE_RPM), 850.0f, 1.0f));
    assert(obd_map_to_boost_bar(query_pid(&transport, OBD_PID_MAP_KPA), OBD_STD_BARO_KPA) < 0.0f);

    obd_mock_ecu_step(&ecu, 10U);
    assert(float_near(query_pid(&transport, OBD_PID_ENGINE_RPM), 4850.0f, 1.0f));
    assert(obd_map_to_boost_bar(query_pid(&transport, OBD_PID_MAP_KPA), OBD_STD_BARO_KPA) > 1.0f);

    /* Simulate ignition off -> timeout triggers Deep Sleep logic later */
    ecu.ecu_awake = false;
    obd_can_frame_t req;
    obd_can_frame_t resp;
    assert(obd_build_pid_request(OBD_PID_ENGINE_RPM, &req) == OBD_OK);
    assert(obd_transport_transact(&transport, &req, &resp, 50U) == OBD_TRANSPORT_ERR_TIMEOUT);
}

static void test_null_guards(void) {
    obd_can_frame_t frame = {0};
    assert(obd_transport_send(NULL, &frame, 10U) == OBD_TRANSPORT_ERR_NULL_ARG);
    assert(obd_transport_recv(NULL, &frame, 10U) == OBD_TRANSPORT_ERR_NULL_ARG);
    assert(obd_transport_transact(NULL, &frame, &frame, 10U) == OBD_TRANSPORT_ERR_NULL_ARG);
}

int main(void) {
    test_mock_roundtrip_all_pids();
    test_mock_dtcs_and_clear_flow();
    test_mock_ecu_asleep_and_step();
    test_null_guards();
    printf("[PASS] All obd_transport & mock ECU integration tests passed!\n");
    return 0;
}