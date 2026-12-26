#include "relay.h"

#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "relay";

static gpio_num_t s_pin = GPIO_NUM_NC;
static bool s_active_low = true;
static bool s_on = false;

static int level_for(bool on)
{
    /* active-low: on -> 0, off -> 1 */
    return s_active_low ? !on : on;
}

esp_err_t relay_init(gpio_num_t pin, bool active_low)
{
    s_pin = pin;
    s_active_low = active_low;
    s_on = false;

    /* set the off level before switching to output so the pump
     * doesn't twitch on for a moment at boot */
    ESP_RETURN_ON_ERROR(gpio_set_level(s_pin, level_for(false)), TAG, "set level failed");

    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "gpio config failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(s_pin, level_for(false)), TAG, "set level failed");

    ESP_LOGI(TAG, "relay on GPIO%d (%s)", pin, active_low ? "active-low" : "active-high");
    return ESP_OK;
}

esp_err_t relay_set(bool on)
{
    if (s_pin == GPIO_NUM_NC) {
        return ESP_ERR_INVALID_STATE;
    }
    if (on == s_on) {
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(gpio_set_level(s_pin, level_for(on)), TAG, "set level failed");
    s_on = on;
    ESP_LOGI(TAG, "pump %s", on ? "ON" : "OFF");
    return ESP_OK;
}

bool relay_is_on(void)
{
    return s_on;
}
