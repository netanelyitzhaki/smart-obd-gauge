#ifndef OBD_TRANSPORT_H
#define OBD_TRANSPORT_H

#include "obd_protocol.h"

#include <stdint.h>

typedef enum {
    OBD_TRANSPORT_OK = 0,
    OBD_TRANSPORT_ERR_NULL_ARG,
    OBD_TRANSPORT_ERR_TIMEOUT,
    OBD_TRANSPORT_ERR_BUS_OFF,
    OBD_TRANSPORT_ERR_TX_FAILED
} obd_transport_status_t;

typedef struct {
    obd_transport_status_t (*send)(void *ctx, const obd_can_frame_t *frame, uint32_t timeout_ms);
    obd_transport_status_t (*recv)(void *ctx, obd_can_frame_t *out_frame, uint32_t timeout_ms);
} obd_transport_ops_t;

typedef struct {
    const obd_transport_ops_t *ops;
    void *ctx;
} obd_transport_t;

obd_transport_status_t obd_transport_send(obd_transport_t *transport,
                                          const obd_can_frame_t *frame,
                                          uint32_t timeout_ms);

obd_transport_status_t obd_transport_recv(obd_transport_t *transport,
                                          obd_can_frame_t *out_frame,
                                          uint32_t timeout_ms);

obd_transport_status_t obd_transport_transact(obd_transport_t *transport,
                                              const obd_can_frame_t *req,
                                              obd_can_frame_t *resp,
                                              uint32_t timeout_ms);

#endif /* OBD_TRANSPORT_H */