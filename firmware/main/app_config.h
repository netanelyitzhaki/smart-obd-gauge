#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* 1 = Run against Mock ECU on the bench; 0 = Use real CAN TWAI bus in vehicle */
#define APP_USE_MOCK_ECU            1

/* 1 = Auto-cycle between the 3 screens and Day/Night mode every 5s on the bench */
#define APP_DEMO_AUTO_CYCLE_SCREENS 1

/* 0 = Log sleep trigger on bench without cutting USB serial; 1 = Enter real Deep Sleep */
#define APP_ENABLE_REAL_DEEP_SLEEP  0

/* CAN Bus (SN65HVD230) */
#define PIN_CAN_TX                  4
#define PIN_CAN_RX                  5

/* 2.8" ILI9341 SPI TFT */
#define PIN_TFT_MOSI                11
#define PIN_TFT_SCLK                12
#define PIN_TFT_MISO                13
#define PIN_TFT_CS                  10
#define PIN_TFT_DC                  9
#define PIN_TFT_RST                 14
#define PIN_TFT_BL_PWM              15

/* Ambient Light Sensor (BH1750 I2C) */
#define PIN_I2C_SDA                 8
#define PIN_I2C_SCL                 18

/* Rotary Encoder (KY-040) */
#define PIN_ENC_CLK                 16
#define PIN_ENC_DT                  17
#define PIN_ENC_SW                  21

/* Battery Voltage Divider (ADC1_CH0) */
#define PIN_BATT_ADC                1

/* Battery Voltage Divider (100k / 22k scales 16V -> ~2.88V safely inside ADC range) */
#define BATT_DIVIDER_R_TOP_OHM      100000.0f
#define BATT_DIVIDER_R_BOT_OHM      22000.0f
#define BATT_PRESENT_MIN_V          5.0f   /* Ignore 0V ADC on USB bench power */
#define BATT_LOW_SLEEP_CUTOFF_V     11.6f

/* FreeRTOS Task Configuration */
#define TASK_POLLER_STACK           4096
#define TASK_POLLER_PRIO            5
#define TASK_POLLER_CORE            0
#define TASK_POLLER_PERIOD_MS       50 /* 20 Hz fast PID polling */

#define TASK_UI_STACK               8192
#define TASK_UI_PRIO                6
#define TASK_UI_CORE                1
#define TASK_UI_PERIOD_MS           20 /* 50 FPS LVGL target */

#define TASK_POWER_STACK            3072
#define TASK_POWER_PRIO             3
#define TASK_POWER_CORE             0
#define DEEP_SLEEP_WAKE_SEC         10ULL

#endif /* APP_CONFIG_H */