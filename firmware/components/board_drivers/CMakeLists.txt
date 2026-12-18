idf_component_register(
    SRCS "src/board_math.c" "src/board_encoder.c" "src/board_backlight.c" "src/board_batt_adc.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES driver esp_adc esp_timer
)
