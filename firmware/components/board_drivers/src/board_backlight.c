#include "board_drivers.h"
#include "board_math.h"

#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"

#define BL_PWM_TIMER        LEDC_TIMER_0
#define BL_PWM_MODE         LEDC_LOW_SPEED_MODE
#define BL_PWM_CHANNEL      LEDC_CHANNEL_0
#define BL_PWM_RES          LEDC_TIMER_10_BIT
#define BL_PWM_MAX_DUTY     1023U
#define BL_PWM_FREQ_HZ      5000U

#define BH1750_I2C_ADDR     0x23U
#define BH1750_CMD_PWR_ON   0x01U
#define BH1750_CMD_CONT_HR  0x10U

static const char *TAG = "board_backlight";

static bool s_pwm_ready = false;
static bool s_enabled = true;
static uint8_t s_last_pct = 80U;
static i2c_master_bus_handle_t s_i2c_bus = NULL;
static i2c_master_dev_handle_t s_bh1750_dev = NULL;
static bool s_bh1750_online = false;

static void apply_pwm_duty(uint8_t pct) {
    if (!s_pwm_ready) {
        return;
    }
    /* 2N3906 PNP high-side switch is active-low (0 = full ON, 1023 = OFF) */
    const uint32_t duty = board_brightness_to_pwm_duty(pct, BL_PWM_MAX_DUTY, true);
    (void)ledc_set_duty(BL_PWM_MODE, BL_PWM_CHANNEL, duty);
    (void)ledc_update_duty(BL_PWM_MODE, BL_PWM_CHANNEL);
}

esp_err_t board_backlight_init(int bl_gpio, int sda_gpio, int scl_gpio) {
    const ledc_timer_config_t timer_cfg = {
        .speed_mode = BL_PWM_MODE,
        .duty_resolution = BL_PWM_RES,
        .timer_num = BL_PWM_TIMER,
        .freq_hz = BL_PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer_cfg), TAG, "LEDC timer config failed");

    const ledc_channel_config_t ch_cfg = {
        .gpio_num = bl_gpio,
        .speed_mode = BL_PWM_MODE,
        .channel = BL_PWM_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = BL_PWM_TIMER,
        .duty = BL_PWM_MAX_DUTY, /* Start OFF until enabled */
        .hpoint = 0
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&ch_cfg), TAG, "LEDC channel config failed");

    s_pwm_ready = true;
    s_enabled = true;
    s_last_pct = 80U;
    apply_pwm_duty(s_last_pct);

    /* Initialize I2C master bus for BH1750 ambient light sensor */
    const i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = (gpio_num_t)sda_gpio,
        .scl_io_num = (gpio_num_t)scl_gpio,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags = {
            .enable_internal_pullup = true
        }
    };
    if (i2c_new_master_bus(&bus_cfg, &s_i2c_bus) != ESP_OK) {
        ESP_LOGW(TAG, "I2C bus init failed; continuing without BH1750 auto-dimming");
        return ESP_OK;
    }

    const i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BH1750_I2C_ADDR,
        .scl_speed_hz = 100000
    };
    if (i2c_master_bus_add_device(s_i2c_bus, &dev_cfg, &s_bh1750_dev) != ESP_OK) {
        ESP_LOGW(TAG, "BH1750 device registration failed; manual dimming only");
        return ESP_OK;
    }

    const uint8_t cmd_on = BH1750_CMD_PWR_ON;
    const uint8_t cmd_mode = BH1750_CMD_CONT_HR;
    if (i2c_master_transmit(s_bh1750_dev, &cmd_on, 1, 50) == ESP_OK &&
        i2c_master_transmit(s_bh1750_dev, &cmd_mode, 1, 50) == ESP_OK) {
        s_bh1750_online = true;
        ESP_LOGI(TAG, "BH1750 ambient light sensor online (addr 0x%02X)", BH1750_I2C_ADDR);
    } else {
        s_bh1750_online = false;
        ESP_LOGW(TAG, "BH1750 not detected on I2C; keeping fixed %u%% brightness", (unsigned)s_last_pct);
    }

    return ESP_OK;
}

void board_backlight_set_percent(uint8_t pct) {
    if (pct > 100U) {
        pct = 100U;
    }
    s_last_pct = pct;
    if (s_enabled) {
        apply_pwm_duty(s_last_pct);
    }
}

void board_backlight_set_enabled(bool enabled) {
    s_enabled = enabled;
    apply_pwm_duty(s_enabled ? s_last_pct : 0U);
}

bool board_backlight_read_lux(float *out_lux) {
    if (!s_bh1750_online || out_lux == NULL || s_bh1750_dev == NULL) {
        return false;
    }

    uint8_t raw[2] = {0U, 0U};
    if (i2c_master_receive(s_bh1750_dev, raw, sizeof(raw), 50) != ESP_OK) {
        return false;
    }

    const uint16_t counts = (uint16_t)(((uint16_t)raw[0] << 8) | raw[1]);
    *out_lux = (float)counts / 1.2f;
    return true;
}
