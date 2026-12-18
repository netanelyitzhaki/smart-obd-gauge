#include "board_drivers.h"
#include "board_math.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "board_batt_adc";

static adc_oneshot_unit_handle_t s_adc_handle = NULL;
static adc_cali_handle_t s_cali_handle = NULL;
static adc_channel_t s_adc_chan = ADC_CHANNEL_0;
static bool s_cali_ready = false;
static bool s_ema_init = false;
static float s_ema_volts = 0.0f;
static float s_r_top = 100000.0f;
static float s_r_bot = 22000.0f;

esp_err_t board_batt_adc_init(int adc_gpio, float r_top_ohm, float r_bot_ohm) {
    s_r_top = r_top_ohm;
    s_r_bot = r_bot_ohm;
    s_ema_init = false;

    adc_unit_t unit = ADC_UNIT_1;
    ESP_RETURN_ON_ERROR(adc_oneshot_io_to_channel(adc_gpio, &unit, &s_adc_chan),
                        TAG, "Invalid ADC GPIO %d", adc_gpio);

    const adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = unit,
        .ulp_mode = ADC_ULP_MODE_DISABLE
    };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_cfg, &s_adc_handle),
                        TAG, "ADC unit init failed");

    const adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(s_adc_handle, s_adc_chan, &chan_cfg),
                        TAG, "ADC channel config failed");

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    const adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id = unit,
        .chan = s_adc_chan,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };
    if (adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali_handle) == ESP_OK) {
        s_cali_ready = true;
    }
#endif

    ESP_LOGI(TAG, "Battery ADC initialized on GPIO %d (calibrated=%d)", adc_gpio, (int)s_cali_ready);
    return ESP_OK;
}

bool board_batt_adc_read_v(float *out_volts) {
    if (s_adc_handle == NULL || out_volts == NULL) {
        return false;
    }

    int raw = 0;
    if (adc_oneshot_read(s_adc_handle, s_adc_chan, &raw) != ESP_OK) {
        return false;
    }

    int mv = 0;
    if (s_cali_ready && adc_cali_raw_to_voltage(s_cali_handle, raw, &mv) == ESP_OK) {
        /* Calibrated millivolts */
    } else {
        mv = (raw * 3100) / 4095;
    }

    const float instant_v = board_adc_mv_to_battery_v(mv, s_r_top, s_r_bot);
    s_ema_volts = board_ema_filter(s_ema_volts, instant_v, 0.25f, s_ema_init);
    s_ema_init = true;

    *out_volts = s_ema_volts;
    return true;
}
