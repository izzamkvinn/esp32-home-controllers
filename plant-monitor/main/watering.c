#include "watering.h"

#include <stdbool.h>

#include "esp_check.h"
#include "esp_log.h"

#include "relay.h"

static const char *TAG = "watering";

static bool s_ready = false;
static int s_start_pct = 30;
static int s_stop_pct = 55;

esp_err_t watering_init(int start_pct, int stop_pct)
{
    if (start_pct < 0 || stop_pct > 100 || start_pct >= stop_pct) {
        ESP_LOGE(TAG, "invalid thresholds start=%d%% stop=%d%%", start_pct, stop_pct);
        return ESP_ERR_INVALID_ARG;
    }

    s_start_pct = start_pct;
    s_stop_pct = stop_pct;
    s_ready = true;

    ESP_LOGI(TAG, "auto-water armed: start <= %d%%, stop >= %d%%",
             s_start_pct, s_stop_pct);
    return ESP_OK;
}

esp_err_t watering_update(int moisture_pct)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }

    if (!relay_is_on() && moisture_pct <= s_start_pct) {
        ESP_LOGI(TAG, "soil dry (%d%% <= %d%%), turning pump ON",
                 moisture_pct, s_start_pct);
        ESP_RETURN_ON_ERROR(relay_set(true), TAG, "failed to start pump");
    } else if (relay_is_on() && moisture_pct >= s_stop_pct) {
        ESP_LOGI(TAG, "target moisture reached (%d%% >= %d%%), turning pump OFF",
                 moisture_pct, s_stop_pct);
        ESP_RETURN_ON_ERROR(relay_set(false), TAG, "failed to stop pump");
    }

    // TODO: safety cutoff timer in case the reservoir runs dry or probe slips out
    return ESP_OK;
}
