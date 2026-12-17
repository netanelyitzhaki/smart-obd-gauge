#include "obd_transport.h"

obd_transport_status_t obd_transport_send(obd_transport_t *transport,
                                          const obd_can_frame_t *frame,
                                          uint32_t timeout_ms) {
    if (transport == NULL || transport->ops == NULL || transport->ops->send == NULL || frame == NULL) {
        return OBD_TRANSPORT_ERR_NULL_ARG;
    }
    return transport->ops->send(transport->ctx, frame, timeout_ms);
}

obd_transport_status_t obd_transport_recv(obd_transport_t *transport,
                                          obd_can_frame_t *out_frame,
                                          uint32_t timeout_ms) {
    if (transport == NULL || transport->ops == NULL || transport->ops->recv == NULL || out_frame == NULL) {
        return OBD_TRANSPORT_ERR_NULL_ARG;
    }
    return transport->ops->recv(transport->ctx, out_frame, timeout_ms);
}

obd_transport_status_t obd_transport_transact(obd_transport_t *transport,
                                              const obd_can_frame_t *req,
                                              obd_can_frame_t *resp,
                                              uint32_t timeout_ms) {
    obd_transport_status_t st = obd_transport_send(transport, req, timeout_ms);
    if (st != OBD_TRANSPORT_OK) {
        return st;
    }
    return obd_transport_recv(transport, resp, timeout_ms);
}