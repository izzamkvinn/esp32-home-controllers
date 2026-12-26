#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "moisture.h"
#include "relay.h"

#define READ_INTERVAL_MS 2000
#define PUMP_RELAY_GPIO  GPIO_NUM_26
#define PUMP_ACTIVE_LOW  true

static const char *TAG = "plant";

void app_main(void)
{
    ESP_LOGI(TAG, "plant-monitor starting");

    ESP_ERROR_CHECK(relay_init(PUMP_RELAY_GPIO, PUMP_ACTIVE_LOW));
    ESP_ERROR_CHECK(moisture_init());

    int dry = 0, wet = 0;
    moisture_get_calibration(&dry, &wet);
    ESP_LOGI(TAG, "using calibration dry=%d wet=%d", dry, wet);

    while (1) {
        int raw = 0;
        int pct = 0;
        if (moisture_read_raw(&raw) == ESP_OK && moisture_read_percent(&pct) == ESP_OK) {
            ESP_LOGI(TAG, "soil raw = %d  moisture = %d%%  pump = %s",
                     raw, pct, relay_is_on() ? "on" : "off");
        } else {
            ESP_LOGW(TAG, "moisture read failed");
        }

        // TODO: turn pump on/off based on moisture threshold
        // TODO: temp/humidity sensor
        vTaskDelay(pdMS_TO_TICKS(READ_INTERVAL_MS));
    }
}
