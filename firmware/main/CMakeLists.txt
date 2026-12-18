idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES obd_protocol obd_transport obd_telemetry ui_lvgl board_drivers
)