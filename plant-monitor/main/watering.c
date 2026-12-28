#include "watering.h"

#include <inttypes.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "relay.h"

static const char *TAG = "watering";

static bool s_ready = false;
static bool s_fault_latched = false;
static int s_start_pct = 30;
static int s_stop_pct = 55;
static uint32_t s_max_run_ms = 15000;
static int64_t s_pump_start_us = 0;

esp_err_t watering_init(int start_pct, int stop_pct, uint32_t max_run_ms)
{
    if (start_pct < 0 || stop_pct > 100 || start_pct >= stop_pct || max_run_ms == 0) {
        ESP_LOGE(TAG, "invalid config start=%d%% stop=%d%% max_run=%" PRIu32 "ms",
                 start_pct, stop_pct, max_run_ms);
        return ESP_ERR_INVALID_ARG;
    }

    s_start_pct = start_pct;
    s_stop_pct = stop_pct;
    s_max_run_ms = max_run_ms;
    s_fault_latched = false;
    s_pump_start_us = 0;
    s_ready = true;

    ESP_LOGI(TAG, "auto-water armed: start <= %d%%, stop >= %d%%, max run %" PRIu32 " ms",
             s_start_pct, s_stop_pct, s_max_run_ms);
    return ESP_OK;
}

esp_err_t watering_update(int moisture_pct)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }

    if (s_fault_latched) {
        if (moisture_pct >= s_stop_pct) {
            s_fault_latched = false;
            ESP_LOGI(TAG, "moisture back at %d%%, clearing pump timeout lockout",
                     moisture_pct);
        } else {
            return ESP_OK;
        }
    }

    if (relay_is_on()) {
        int64_t elapsed_ms = (esp_timer_get_time() - s_pump_start_us) / 1000;

        if (moisture_pct >= s_stop_pct) {
            ESP_LOGI(TAG, "target moisture reached (%d%% >= %d%%) after %lld ms, turning pump OFF",
                     moisture_pct, s_stop_pct, (long long)elapsed_ms);
            ESP_RETURN_ON_ERROR(relay_set(false), TAG, "failed to stop pump");
        } else if (elapsed_ms >= (int64_t)s_max_run_ms) {
            ESP_LOGE(TAG, "pump ran %lld ms without reaching %d%%, latching safety cutoff",
                     (long long)elapsed_ms, s_stop_pct);
            s_fault_latched = true;
            // TODO: blink status LED on lockout so an empty tank is obvious without serial
            ESP_RETURN_ON_ERROR(relay_set(false), TAG, "failed to stop pump");
        }
    } else if (moisture_pct <= s_start_pct) {
        ESP_LOGI(TAG, "soil dry (%d%% <= %d%%), turning pump ON",
                 moisture_pct, s_start_pct);
        ESP_RETURN_ON_ERROR(relay_set(true), TAG, "failed to start pump");
        s_pump_start_us = esp_timer_get_time();
    }

    return ESP_OK;
}

bool watering_is_faulted(void)
{
    return s_fault_latched;
}

void watering_clear_fault(void)
{
    s_fault_latched = false;
}
