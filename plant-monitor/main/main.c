#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "moisture.h"

#define READ_INTERVAL_MS 2000

static const char *TAG = "plant";

void app_main(void)
{
    ESP_LOGI(TAG, "plant-monitor starting");

    ESP_ERROR_CHECK(moisture_init());

    while (1) {
        int raw = 0;
        if (moisture_read_raw(&raw) == ESP_OK) {
            ESP_LOGI(TAG, "soil raw = %d", raw);
        } else {
            ESP_LOGW(TAG, "moisture read failed");
        }

        // TODO: pump relay
        // TODO: temp/humidity sensor
        vTaskDelay(pdMS_TO_TICKS(READ_INTERVAL_MS));
    }
}
