#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "dht22.h"
#include "moisture.h"
#include "relay.h"
#include "sensors.h"
#include "watering.h"

#define READ_INTERVAL_MS 2000
#define PUMP_RELAY_GPIO  GPIO_NUM_26
#define PUMP_ACTIVE_LOW  true
#define DHT22_GPIO       GPIO_NUM_4

/* hysteresis band so the relay doesn't chatter around one number */
#define WATER_START_PCT  30
#define WATER_STOP_PCT   55

/* cut pump if a single watering run exceeds 15s (empty tank / loose probe) */
#define PUMP_MAX_RUN_MS  15000

/* if no sample shows up for 3 periods, assume the sensor task is stuck */
#define SAMPLE_TIMEOUT_MS (READ_INTERVAL_MS * 3)

static const char *TAG = "plant";

static void handle_sample(const sensor_sample_t *s)
{
    if (s->soil_ok) {
        if (watering_update(s->soil_pct) != ESP_OK) {
            ESP_LOGW(TAG, "watering update failed");
        }
        const char *pump_state = watering_is_faulted()
                                     ? "lockout"
                                     : (relay_is_on() ? "on" : "off");
        ESP_LOGI(TAG, "soil raw = %d  moisture = %d%%  pump = %s",
                 s->soil_raw, s->soil_pct, pump_state);
    } else {
        ESP_LOGW(TAG, "moisture read failed");
        if (relay_is_on()) {
            (void)relay_set(false);
        }
    }

    if (s->air_ok) {
        ESP_LOGI(TAG, "air temp = %.1f C  humidity = %.1f%%",
                 s->temperature_c, s->humidity_pct);
    } else {
        ESP_LOGW(TAG, "dht22 read failed");
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "plant-monitor starting");

    ESP_ERROR_CHECK(relay_init(PUMP_RELAY_GPIO, PUMP_ACTIVE_LOW));
    ESP_ERROR_CHECK(moisture_init());
    ESP_ERROR_CHECK(dht22_init(DHT22_GPIO));
    ESP_ERROR_CHECK(watering_init(WATER_START_PCT, WATER_STOP_PCT, PUMP_MAX_RUN_MS));

    int dry = 0, wet = 0;
    moisture_get_calibration(&dry, &wet);
    ESP_LOGI(TAG, "using calibration dry=%d wet=%d", dry, wet);

    QueueHandle_t samples = NULL;
    ESP_ERROR_CHECK(sensors_start(READ_INTERVAL_MS, &samples));

    while (1) {
        sensor_sample_t s;
        if (xQueueReceive(samples, &s, pdMS_TO_TICKS(SAMPLE_TIMEOUT_MS)) == pdTRUE) {
            handle_sample(&s);
        } else {
            ESP_LOGE(TAG, "no sensor data for %d ms", SAMPLE_TIMEOUT_MS);
            if (relay_is_on()) {
                (void)relay_set(false);
            }
        }
    }
}
