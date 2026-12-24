#include "moisture.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"

#define MOISTURE_ADC_UNIT     ADC_UNIT_1
#define MOISTURE_ADC_CHANNEL  ADC_CHANNEL_6 /* GPIO34 */
#define MOISTURE_SAMPLES      16

static const char *TAG = "moisture";

static adc_oneshot_unit_handle_t s_adc = NULL;

esp_err_t moisture_init(void)
{
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = MOISTURE_ADC_UNIT,
    };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_cfg, &s_adc), TAG, "adc unit init failed");

    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = ADC_ATTEN_DB_12,   /* full 0 - ~3.1V range */
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(s_adc, MOISTURE_ADC_CHANNEL, &chan_cfg),
                        TAG, "adc channel config failed");

    ESP_LOGI(TAG, "sensor ready on ADC1 ch%d", MOISTURE_ADC_CHANNEL);
    return ESP_OK;
}

esp_err_t moisture_read_raw(int *out_raw)
{
    if (s_adc == NULL || out_raw == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* the reading jitters a lot, just average a few samples for now */
    int sum = 0;
    for (int i = 0; i < MOISTURE_SAMPLES; i++) {
        int v = 0;
        ESP_RETURN_ON_ERROR(adc_oneshot_read(s_adc, MOISTURE_ADC_CHANNEL, &v), TAG, "adc read failed");
        sum += v;
    }
    *out_raw = sum / MOISTURE_SAMPLES;

    // TODO: calibrate dry/wet values and convert to percent
    return ESP_OK;
}
