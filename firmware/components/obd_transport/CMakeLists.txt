idf_component_register(
    SRCS "src/obd_transport.c" "src/obd_transport_mock.c" "src/obd_transport_twai.c"
    INCLUDE_DIRS "include"
    REQUIRES obd_protocol driver esp_timer
)