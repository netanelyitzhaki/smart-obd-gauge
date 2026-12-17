#ifndef OBD_TRANSPORT_TWAI_H
#define OBD_TRANSPORT_TWAI_H

#include "obd_transport.h"

#include <stdint.h>

typedef struct {
    int tx_gpio;
    int rx_gpio;
    bool initialized;
} obd_twai_ctx_t;

obd_transport_status_t obd_twai_init(obd_twai_ctx_t *ctx,
                                     int tx_gpio,
                                     int rx_gpio,
                                     obd_transport_t *out_transport);

void obd_twai_deinit(obd_twai_ctx_t *ctx);

#endif /* OBD_TRANSPORT_TWAI_H */