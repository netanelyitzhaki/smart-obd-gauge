#ifndef OBD_PROTOCOL_H
#define OBD_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OBD_CAN_REQ_ID       0x7DFU
#define OBD_CAN_RESP_MIN_ID  0x7E8U
#define OBD_CAN_RESP_MAX_ID  0x7EFU
#define OBD_CAN_MAX_DLC      8U
#define OBD_STD_BARO_KPA     101.325f

typedef enum {
    OBD_OK = 0,
    OBD_ERR_NULL_ARG,
    OBD_ERR_INVALID_FRAME,
    OBD_ERR_UNSUPPORTED_PID,
    OBD_ERR_BUFFER_TOO_SMALL
} obd_status_t;

typedef enum {
    OBD_PID_ENGINE_LOAD  = 0x04, /* %:     (A * 100) / 255 */
    OBD_PID_COOLANT_TEMP = 0x05, /* deg C: A - 40 */
    OBD_PID_STFT_BANK1   = 0x06, /* %:     ((A - 128) * 100) / 128 */
    OBD_PID_LTFT_BANK1   = 0x07, /* %:     ((A - 128) * 100) / 128 */
    OBD_PID_MAP_KPA      = 0x0B, /* kPa:   A */
    OBD_PID_ENGINE_RPM   = 0x0C, /* RPM:   ((A * 256) + B) / 4 */
    OBD_PID_VEHICLE_SPEED = 0x0D, /* km/h:  A */
    OBD_PID_INTAKE_TEMP  = 0x0F, /* deg C: A - 40 */
    OBD_PID_THROTTLE_POS = 0x11, /* %:     (A * 100) / 255 */
    OBD_PID_MODULE_VOLT  = 0x42  /* Volts: ((A * 256) + B) / 1000 */
} obd_pid_t;

typedef struct {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[OBD_CAN_MAX_DLC];
} obd_can_frame_t;

#define OBD_DTC_STR_LEN      6U /* Format: "P0171\0" */

typedef struct {
    char code[OBD_DTC_STR_LEN]; /* Format: "P0171\0" */
} obd_dtc_t;

obd_status_t obd_build_pid_request(obd_pid_t pid, obd_can_frame_t *out_frame);
obd_status_t obd_build_mode03_request(obd_can_frame_t *out_frame);
obd_status_t obd_build_mode04_request(obd_can_frame_t *out_frame);
obd_status_t obd_build_mode07_request(obd_can_frame_t *out_frame);

obd_status_t obd_decode_pid_response(const obd_can_frame_t *frame,
                                     obd_pid_t *out_pid,
                                     float *out_value);

obd_status_t obd_decode_dtc_bytes(uint8_t hi, uint8_t lo, obd_dtc_t *out_dtc);

obd_status_t obd_decode_mode03_single_frame(const obd_can_frame_t *frame,
                                            obd_dtc_t *out_dtcs,
                                            size_t max_dtcs,
                                            size_t *out_count);

obd_status_t obd_decode_mode07_single_frame(const obd_can_frame_t *frame,
                                            obd_dtc_t *out_dtcs,
                                            size_t max_dtcs,
                                            size_t *out_count);

bool obd_is_mode04_ack(const obd_can_frame_t *frame);

float obd_map_to_boost_bar(float map_kpa, float baro_kpa);

/* Returns 0 for Neutral/Coasting, or 1..5 for estimated forward gear */
uint8_t obd_estimate_gear(float rpm, float speed_kmh);

#endif /* OBD_PROTOCOL_H */