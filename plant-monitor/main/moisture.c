#include "moisture.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"
#include "sdkconfig.h"

#define MOISTURE_ADC_UNIT     ADC_UNIT_1
#define MOISTURE_ADC_CHANNEL  ((adc_channel_t)CONFIG_PLANT_SOIL_ADC_CHANNEL)
#define MOISTURE_SAMPLES      16

/* defaults come from menuconfig (measured on my sensor: air ~2870, water ~1260) */
#define MOISTURE_DEFAULT_DRY  CONFIG_PLANT_SOIL_DRY_RAW
#define MOISTURE_DEFAULT_WET  CONFIG_PLANT_SOIL_WET_RAW

_Static_assert(MOISTURE_DEFAULT_DRY > MOISTURE_DEFAULT_WET + 100,
               "PLANT_SOIL_DRY_RAW must exceed PLANT_SOIL_WET_RAW by > 100");

static const char *TAG = "moisture";

static adc_oneshot_unit_handle_t s_adc = NULL;
static int s_dry_raw = MOISTURE_DEFAULT_DRY;
static int s_wet_raw = MOISTURE_DEFAULT_WET;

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

    return ESP_OK;
}

esp_err_t moisture_read_percent(int *out_pct)
{
    if (out_pct == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    int raw = 0;
    ESP_RETURN_ON_ERROR(moisture_read_raw(&raw), TAG, "raw read failed");

    /* sensor is inverted: dry -> high raw, wet -> low raw */
    int span = s_dry_raw - s_wet_raw;
    int pct = ((s_dry_raw - raw) * 100) / span;

    if (pct < 0) {
        pct = 0;
    } else if (pct > 100) {
        pct = 100;
    }

    *out_pct = pct;
    return ESP_OK;
}

esp_err_t moisture_set_calibration(int dry_raw, int wet_raw)
{
    /* dry must read higher than wet, and leave some room between them */
    if (dry_raw <= wet_raw + 100 || dry_raw > 4095 || wet_raw < 0) {
        ESP_LOGW(TAG, "bad calibration dry=%d wet=%d, ignoring", dry_raw, wet_raw);
        return ESP_ERR_INVALID_ARG;
    }

    s_dry_raw = dry_raw;
    s_wet_raw = wet_raw;
    ESP_LOGI(TAG, "calibration set: dry=%d wet=%d", dry_raw, wet_raw);

    // TODO: save to NVS so it survives a reboot
    return ESP_OK;
}

void moisture_get_calibration(int *dry_raw, int *wet_raw)
{
    if (dry_raw) {
        *dry_raw = s_dry_raw;
    }
    if (wet_raw) {
        *wet_raw = s_wet_raw;
    }
}
