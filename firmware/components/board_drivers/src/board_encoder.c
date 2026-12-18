#include "board_drivers.h"
#include "board_math.h"

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "board_encoder";

/* 16-entry Gray-code quadrature lookup table */
static const int8_t QEM_TABLE[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
};

static portMUX_TYPE s_enc_mux = portMUX_INITIALIZER_UNLOCKED;
static int s_clk_gpio = -1;
static int s_dt_gpio = -1;
static int s_sw_gpio = -1;
static uint8_t s_enc_state = 0U;
static int8_t s_quarter_steps = 0;
static int32_t s_detent_delta = 0;
static board_btn_fsm_t s_btn_fsm;
static bool s_initialized = false;

static void encoder_isr_handler(void *arg) {
    (void)arg;

    const uint8_t clk = (uint8_t)(gpio_get_level((gpio_num_t)s_clk_gpio) & 1);
    const uint8_t dt = (uint8_t)(gpio_get_level((gpio_num_t)s_dt_gpio) & 1);
    const uint8_t ab = (uint8_t)((clk << 1) | dt);

    portENTER_CRITICAL_ISR(&s_enc_mux);
    s_enc_state = (uint8_t)(((s_enc_state << 2) | ab) & 0x0FU);
    s_quarter_steps = (int8_t)(s_quarter_steps + QEM_TABLE[s_enc_state]);

    if (s_quarter_steps >= 4) {
        s_detent_delta++;
        s_quarter_steps = 0;
    } else if (s_quarter_steps <= -4) {
        s_detent_delta--;
        s_quarter_steps = 0;
    }
    portEXIT_CRITICAL_ISR(&s_enc_mux);
}

esp_err_t board_encoder_init(int clk_gpio, int dt_gpio, int sw_gpio) {
    s_clk_gpio = clk_gpio;
    s_dt_gpio = dt_gpio;
    s_sw_gpio = sw_gpio;
    board_btn_fsm_init(&s_btn_fsm);

    const gpio_config_t rot_cfg = {
        .pin_bit_mask = (1ULL << (uint32_t)clk_gpio) | (1ULL << (uint32_t)dt_gpio),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    ESP_RETURN_ON_ERROR(gpio_config(&rot_cfg), TAG, "Encoder CLK/DT GPIO config failed");

    const gpio_config_t sw_cfg = {
        .pin_bit_mask = (1ULL << (uint32_t)sw_gpio),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_RETURN_ON_ERROR(gpio_config(&sw_cfg), TAG, "Encoder SW GPIO config failed");

    const uint8_t clk = (uint8_t)(gpio_get_level((gpio_num_t)clk_gpio) & 1);
    const uint8_t dt = (uint8_t)(gpio_get_level((gpio_num_t)dt_gpio) & 1);
    s_enc_state = (uint8_t)((clk << 1) | dt);
    s_quarter_steps = 0;
    s_detent_delta = 0;

    esp_err_t isr_err = gpio_install_isr_service(0);
    if (isr_err != ESP_OK && isr_err != ESP_ERR_INVALID_STATE) {
        return isr_err;
    }

    ESP_RETURN_ON_ERROR(gpio_isr_handler_add((gpio_num_t)clk_gpio, encoder_isr_handler, NULL),
                        TAG, "Add CLK ISR failed");
    ESP_RETURN_ON_ERROR(gpio_isr_handler_add((gpio_num_t)dt_gpio, encoder_isr_handler, NULL),
                        TAG, "Add DT ISR failed");

    s_initialized = true;
    return ESP_OK;
}

board_input_event_t board_encoder_poll(void) {
    if (!s_initialized) {
        return BOARD_INPUT_NONE;
    }

    int32_t step = 0;
    portENTER_CRITICAL(&s_enc_mux);
    if (s_detent_delta > 0) {
        s_detent_delta--;
        step = 1;
    } else if (s_detent_delta < 0) {
        s_detent_delta++;
        step = -1;
    }
    portEXIT_CRITICAL(&s_enc_mux);

    if (step > 0) {
        return BOARD_INPUT_CW;
    }
    if (step < 0) {
        return BOARD_INPUT_CCW;
    }

    const bool pressed = (gpio_get_level((gpio_num_t)s_sw_gpio) == 0);
    const uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000LL);
    const board_btn_event_t btn_ev = board_btn_fsm_update(&s_btn_fsm, pressed, now_ms);

    if (btn_ev == BOARD_BTN_LONG_PRESS) {
        return BOARD_INPUT_LONG_PRESS;
    }
    if (btn_ev == BOARD_BTN_SHORT_PRESS) {
        return BOARD_INPUT_SHORT_PRESS;
    }
    return BOARD_INPUT_NONE;
}
