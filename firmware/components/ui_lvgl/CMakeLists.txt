idf_component_register(
    SRCS "src/ui_state.c" "src/ui_misfire_wizard.c" "src/ui_display.c" "src/ui_screens.c"
    INCLUDE_DIRS "include"
    REQUIRES obd_telemetry
    PRIV_REQUIRES driver esp_lcd
)