#include "obd_protocol.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool float_near(float a, float b, float eps) {
    const float diff = a - b;
    return (diff >= -eps) && (diff <= eps);
}

static void test_build_request(void) {
    obd_can_frame_t req;
    assert(obd_build_pid_request(OBD_PID_ENGINE_RPM, &req) == OBD_OK);
    assert(req.id == OBD_CAN_REQ_ID);
    assert(req.dlc == 8U);
    assert(req.data[0] == 0x02U && req.data[1] == 0x01U && req.data[2] == 0x0CU);
    assert(obd_build_pid_request(OBD_PID_ENGINE_RPM, NULL) == OBD_ERR_NULL_ARG);
}

static void test_decode_pids(void) {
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

    /* RPM: 0x3200 (12800) / 4 = 3200 RPM */
    const obd_can_frame_t f_rpm = {0x7E8U, 8U, {0x04, 0x41, 0x0C, 0x32, 0x00, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_rpm, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_ENGINE_RPM && float_near(val, 3200.0f, 0.01f));

    /* Voltage: 0x3778 (14200 mV) = 14.2V */
    const obd_can_frame_t f_volt = {0x7E8U, 8U, {0x04, 0x41, 0x42, 0x37, 0x78, 0x55, 0x55, 0x55}};
    assert(obd_decode_pid_response(&f_volt, &pid, &val) == OBD_OK);
    assert(pid == OBD_PID_MODULE_VOLT && float_near(val, 14.2f, 0.001f));
}

static void test_decode_dtcs(void) {
    const obd_can_frame_t f_dtcs = {0x7E8U, 8U, {0x06, 0x43, 0x02, 0x01, 0x71, 0x03, 0x00, 0x55}};
    obd_dtc_t dtcs[2];
    size_t count = 0;

    assert(obd_decode_mode03_single_frame(&f_dtcs, dtcs, 2U, &count) == OBD_OK);
    assert(count == 2U);
    assert(strcmp(dtcs[0].code, "P0171") == 0);
    assert(strcmp(dtcs[1].code, "P0300") == 0);

    obd_dtc_t u_code;
    assert(obd_decode_dtc_bytes(0xC1U, 0x00U, &u_code) == OBD_OK);
    assert(strcmp(u_code.code, "U0100") == 0);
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
    test_build_request();
    test_decode_pids();
    test_decode_dtcs();
    test_error_cases();
    printf("[PASS] All obd_protocol unit tests passed!\n");
    return 0;
}