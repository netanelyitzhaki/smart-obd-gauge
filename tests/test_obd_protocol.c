#include "obd_protocol.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool float_near(float a, float b, float eps) {
    const float diff = a - b;
    return (diff >= -eps) && (diff <= eps);
}

static void test_build_requests(void) {
    obd_can_frame_t req;

    /* Mode 01 PID request */
    assert(obd_build_pid_request(OBD_PID_ENGINE_RPM, &req) == OBD_OK);
    assert(req.id == OBD_CAN_REQ_ID);
    assert(req.dlc == 8U);
    assert(req.data[0] == 0x02U && req.data[1] == 0x01U && req.data[2] == 0x0CU);
    assert(obd_build_pid_request(OBD_PID_ENGINE_RPM, NULL) == OBD_ERR_NULL_ARG);

    /* Mode 03 read DTCs request */
    assert(obd_build_mode03_request(&req) == OBD_OK);
    assert(req.id == OBD_CAN_REQ_ID && req.dlc == 8U);
    assert(req.data[0] == 0x01U && req.data[1] == 0x03U && req.data[2] == 0x55U);
    assert(obd_build_mode03_request(NULL) == OBD_ERR_NULL_ARG);

    /* Mode 04 clear DTCs request */
    assert(obd_build_mode04_request(&req) == OBD_OK);
    assert(req.id == OBD_CAN_REQ_ID && req.dlc == 8U);
    assert(req.data[0] == 0x01U && req.data[1] == 0x04U && req.data[2] == 0x55U);
    assert(obd_build_mode04_request(NULL) == OBD_ERR_NULL_ARG);

    /* Mode 07 pending DTCs request */
    assert(obd_build_mode07_request(&req) == OBD_OK);
    assert(req.id == OBD_CAN_REQ_ID && req.dlc == 8U);
    assert(req.data[0] == 0x01U && req.data[1] == 0x07U && req.data[2] == 0x55U);
    assert(obd_build_mode07_request(NULL) == OBD_ERR_NULL_ARG);
}

static void test_decode_driving_pids(void) {
    obd_pid_t pid;
    float val = 0.0f;

    /* Coolant: 0x83 (131) - 40 = 91 C */
    const obd_can_frame_t f_coolant = {0x7E8U, 8U, {0x03, 0x41, 0x05, 0x83, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_coolant, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_COOLANT_TEMP && float_near(val, 91.0f, 0.01f));

    /* Negative Coolant edge case: 0x00 -> -40 C */
    const obd_can_frame_t f_cold = {0x7E8U, 8U, {0x03, 0x41, 0x05, 0x00, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_cold, &pid, &val) == OBD_OK);
    assert(float_near(val, -40.0f, 0.01f));

    /* MAP: 0x91 (145 kPa) */
    const obd_can_frame_t f_map = {0x7E8U, 8U, {0x03, 0x41, 0x0B, 0x91, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_map, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_MAP_KPA && float_near(val, 145.0f, 0.01f));

    /* Boost helper: positive boost and vacuum */
    assert(float_near(obd_map_to_boost_bar(221.325f, OBD_STD_BARO_KPA), 1.2f, 0.005f));
    assert(float_near(obd_map_to_boost_bar(31.325f, OBD_STD_BARO_KPA), -0.7f, 0.005f));

    /* RPM: 0x3200 (12800) / 4 = 3200 RPM */
    const obd_can_frame_t f_rpm = {0x7E8U, 8U, {0x04, 0x41, 0x0C, 0x32, 0x00, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_rpm, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_ENGINE_RPM && float_near(val, 3200.0f, 0.01f));

    /* Vehicle Speed: 0x64 (100 km/h) */
    const obd_can_frame_t f_spd = {0x7E8U, 8U, {0x03, 0x41, 0x0D, 0x64, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_spd, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_VEHICLE_SPEED && float_near(val, 100.0f, 0.01f));

    /* Gear estimator: Neutral, Gears 1..5, and coasting */
    assert(obd_estimate_gear(850.0f, 0.0f) == 0U);
    assert(obd_estimate_gear(3900.0f, 30.0f) == 1U);
    assert(obd_estimate_gear(3600.0f, 50.0f) == 2U);
    assert(obd_estimate_gear(4850.0f, 100.0f) == 3U);
    assert(obd_estimate_gear(3240.0f, 90.0f) == 4U);
    assert(obd_estimate_gear(2800.0f, 100.0f) == 5U);
    assert(obd_estimate_gear(850.0f, 90.0f) == 0U);
}

static void test_decode_diagnostics_pids(void) {
    obd_pid_t pid;
    float val = 0.0f;

    /* STFT: 0x82 (130) -> ((130 - 128) * 100) / 128 = +1.5625% */
    const obd_can_frame_t f_stft = {0x7E8U, 8U, {0x03, 0x41, 0x06, 0x82, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_stft, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_STFT_BANK1 && float_near(val, 1.5625f, 0.001f));

    /* LTFT: 0x7F (127) -> ((127 - 128) * 100) / 128 = -0.78125% */
    const obd_can_frame_t f_ltft = {0x7E8U, 8U, {0x03, 0x41, 0x07, 0x7F, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_ltft, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_LTFT_BANK1 && float_near(val, -0.78125f, 0.001f));

    /* Fuel trim minimum edge: 0x00 -> -100.0% */
    const obd_can_frame_t f_trim_min = {0x7E8U, 8U, {0x03, 0x41, 0x06, 0x00, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_trim_min, &pid, &val) == OBD_OK);
    assert(float_near(val, -100.0f, 0.01f));

    /* Engine Load: 0x6B (107) -> 107 * 100 / 255 = 41.96% */
    const obd_can_frame_t f_load = {0x7E8U, 8U, {0x03, 0x41, 0x04, 0x6B, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_load, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_ENGINE_LOAD && float_near(val, 41.96f, 0.05f));

    /* Throttle Position: 0xFF (255) -> 100.0% */
    const obd_can_frame_t f_tps = {0x7E8U, 8U, {0x03, 0x41, 0x11, 0xFF, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_tps, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_THROTTLE_POS && float_near(val, 100.0f, 0.01f));

    /* Intake Air Temp: 0x4A (74) - 40 = 34 C */
    const obd_can_frame_t f_iat = {0x7E8U, 8U, {0x03, 0x41, 0x0F, 0x4A, 0x55, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_iat, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_INTAKE_TEMP && float_near(val, 34.0f, 0.01f));
}

static void test_decode_dtcs_and_clear_ack(void) {
    const obd_can_frame_t f_dtcs = {0x7E8U, 8U, {0x06, 0x43, 0x02, 0x01, 0x71, 0x03, 0x00, 0x55}};
    obd_dtc_t dtcs[2];
    size_t count = 0U;

    assert(obd_decode_mode03_single_frame(&f_dtcs, dtcs, 2U, &count) == OBD_OK);
    assert(count == 2U);
    assert(strcmp(dtcs[0].code, "P0171") == 0);
    assert(strcmp(dtcs[1].code, "P0300") == 0);

    obd_dtc_t u_code;
    assert(obd_decode_dtc_bytes(0xC1U, 0x00U, &u_code) == OBD_OK);
    assert(strcmp(u_code.code, "U0100") == 0);

    /* Mode 07 pending DTCs response (0x47): P0302 */
    const obd_can_frame_t f_pend = {0x7E8U, 8U, {0x04, 0x47, 0x01, 0x03, 0x02, 0x55, 0x55, 0x55}};
    obd_dtc_t pend_dtcs[2];
    size_t pend_count = 0U;
    assert(obd_decode_mode07_single_frame(&f_pend, pend_dtcs, 2U, &pend_count) == OBD_OK);
    assert(pend_count == 1U);
    assert(strcmp(pend_dtcs[0].code, "P0302") == 0);
    assert(obd_decode_mode07_single_frame(&f_dtcs, pend_dtcs, 2U, &pend_count) == OBD_ERR_INVALID_FRAME);

    /* Mode 04 clear confirmation (0x44) */
    const obd_can_frame_t f_ack = {0x7E8U, 8U, {0x01, 0x44, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55}};
    const obd_can_frame_t f_nrc = {0x7E8U, 8U, {0x03, 0x7F, 0x04, 0x22, 0x55, 0x55, 0x55, 0x55}};
    const obd_can_frame_t f_bad_dlc = {0x7E8U, 1U, {0x01, 0x44, 0, 0, 0, 0, 0, 0}};

    assert(obd_is_mode04_ack(&f_ack) == true);
    assert(obd_is_mode04_ack(&f_nrc) == false);
    assert(obd_is_mode04_ack(&f_bad_dlc) == false);
    assert(obd_is_mode04_ack(NULL) == false);
}

static void test_error_cases(void) {
    obd_pid_t pid;
    float val;

    /* Invalid CAN ID */
    const obd_can_frame_t bad_id = {0x123U, 8U, {0x03, 0x41, 0x05, 0x80, 0, 0, 0, 0}};
    assert(obd_decode_pid_response(&bad_id, &pid, &val) == OBD_ERR_INVALID_FRAME);

    /* Truncated 2-byte PID (pci_len = 3 instead of 4) */
    const obd_can_frame_t short_rpm = {0x7E8U, 8U, {0x03, 0x41, 0x0C, 0x32, 0, 0, 0, 0}};
    assert(obd_decode_pid_response(&short_rpm, &pid, &val) == OBD_ERR_INVALID_FRAME);

    /* Unsupported PID */
    const obd_can_frame_t bad_pid = {0x7E8U, 8U, {0x03, 0x41, 0x99, 0x00, 0, 0, 0, 0}};
    assert(obd_decode_pid_response(&bad_pid, &pid, &val) == OBD_ERR_UNSUPPORTED_PID);
}

int main(void) {
    test_build_requests();
    test_decode_driving_pids();
    test_decode_diagnostics_pids();
    test_decode_dtcs_and_clear_ack();
    test_error_cases();
    printf("[PASS] All obd_protocol unit tests passed!\n");
    return 0;
}