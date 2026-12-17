idf_component_register(
    SRCS "src/obd_telemetry.c"
    INCLUDE_DIRS "include"
    REQUIRES obd_protocol obd_transport
)