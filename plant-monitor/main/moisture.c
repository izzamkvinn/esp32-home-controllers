#include "moisture.h"

#include <stdbool.h>
#include <stdint.h>

#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#define MOISTURE_ADC_UNIT       ADC_UNIT_1
#define MOISTURE_ADC_CHANNEL    ((adc_channel_t)CONFIG_PLANT_SOIL_ADC_CHANNEL)
#define MOISTURE_SAMPLES        16

/* defaults come from menuconfig (measured on my sensor: air ~2870, water ~1260) */
#define MOISTURE_DEFAULT_DRY    CONFIG_PLANT_SOIL_DRY_RAW
#define MOISTURE_DEFAULT_WET    CONFIG_PLANT_SOIL_WET_RAW

#define MOISTURE_NVS_NAMESPACE  "plant_cal"
#define MOISTURE_NVS_KEY_DRY    "dry_raw"
#define MOISTURE_NVS_KEY_WET    "wet_raw"

_Static_assert(MOISTURE_DEFAULT_DRY > MOISTURE_DEFAULT_WET + 100,
               "PLANT_SOIL_DRY_RAW must exceed PLANT_SOIL_WET_RAW by > 100");

static const char *TAG = "moisture";

static adc_oneshot_unit_handle_t s_adc = NULL;
static int s_dry_raw = MOISTURE_DEFAULT_DRY;
static int s_wet_raw = MOISTURE_DEFAULT_WET;

static bool is_valid_calibration(int dry_raw, int wet_raw)
{
    /* dry must read higher than wet, and leave enough span between them */
    return (wet_raw >= 0 && dry_raw <= 4095 && dry_raw > wet_raw + 100);
}

static void load_calibration_from_nvs(void)
{
    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(MOISTURE_NVS_NAMESPACE, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "no saved calibration in NVS, using defaults dry=%d wet=%d",
                 s_dry_raw, s_wet_raw);
        return;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nvs_open failed (%s), using defaults", esp_err_to_name(err));
        return;
    }

    int32_t dry = 0;
    int32_t wet = 0;
    esp_err_t err_dry = nvs_get_i32(h, MOISTURE_NVS_KEY_DRY, &dry);
    esp_err_t err_wet = nvs_get_i32(h, MOISTURE_NVS_KEY_WET, &wet);
    nvs_close(h);

    if (err_dry == ESP_ERR_NVS_NOT_FOUND || err_wet == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "incomplete calibration in NVS, using defaults dry=%d wet=%d",
                 s_dry_raw, s_wet_raw);
        return;
    }
    if (err_dry != ESP_OK || err_wet != ESP_OK) {
        ESP_LOGW(TAG, "failed reading NVS keys, using defaults");
        return;
    }

    if (!is_valid_calibration((int)dry, (int)wet)) {
        ESP_LOGW(TAG, "stored NVS calibration dry=%d wet=%d invalid, using defaults",
                 (int)dry, (int)wet);
        return;
    }

    s_dry_raw = (int)dry;
    s_wet_raw = (int)wet;
    ESP_LOGI(TAG, "loaded calibration from NVS: dry=%d wet=%d", s_dry_raw, s_wet_raw);
}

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

    load_calibration_from_nvs();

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
    if (!is_valid_calibration(dry_raw, wet_raw)) {
        ESP_LOGW(TAG, "bad calibration dry=%d wet=%d, ignoring", dry_raw, wet_raw);
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t h = 0;
    ESP_RETURN_ON_ERROR(nvs_open(MOISTURE_NVS_NAMESPACE, NVS_READWRITE, &h),
                        TAG, "nvs_open failed");

    esp_err_t err = nvs_set_i32(h, MOISTURE_NVS_KEY_DRY, (int32_t)dry_raw);
    if (err == ESP_OK) {
        err = nvs_set_i32(h, MOISTURE_NVS_KEY_WET, (int32_t)wet_raw);
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);

    ESP_RETURN_ON_ERROR(err, TAG, "failed saving calibration to NVS");

    s_dry_raw = dry_raw;
    s_wet_raw = wet_raw;
    ESP_LOGI(TAG, "calibration saved to NVS: dry=%d wet=%d", dry_raw, wet_raw);

    // TODO: button or serial command to capture live dry/wet points without reflashing
    return ESP_OK;
}

esp_err_t moisture_reset_calibration(void)
{
    nvs_handle_t h = 0;
    esp_err_t err = nvs_open(MOISTURE_NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = nvs_erase_all(h);
        if (err == ESP_OK) {
            err = nvs_commit(h);
        }
        nvs_close(h);
    } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        err = ESP_OK;
    }

    ESP_RETURN_ON_ERROR(err, TAG, "failed erasing NVS calibration");

    s_dry_raw = MOISTURE_DEFAULT_DRY;
    s_wet_raw = MOISTURE_DEFAULT_WET;
    ESP_LOGI(TAG, "calibration reset to defaults: dry=%d wet=%d", s_dry_raw, s_wet_raw);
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
