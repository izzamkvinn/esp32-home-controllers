#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "dht22.h"
#include "moisture.h"
#include "relay.h"
#include "sensors.h"
#include "watering.h"

#define READ_INTERVAL_MS   CONFIG_PLANT_READ_INTERVAL_MS
#define PUMP_RELAY_GPIO    ((gpio_num_t)CONFIG_PLANT_PUMP_RELAY_GPIO)
#ifdef CONFIG_PLANT_PUMP_ACTIVE_LOW
#define PUMP_ACTIVE_LOW    true
#else
#define PUMP_ACTIVE_LOW    false
#endif
#define DHT22_GPIO         ((gpio_num_t)CONFIG_PLANT_DHT22_GPIO)

/* hysteresis band so the relay doesn't chatter around one number */
#define WATER_START_PCT    CONFIG_PLANT_WATER_START_PCT
#define WATER_STOP_PCT     CONFIG_PLANT_WATER_STOP_PCT

_Static_assert(WATER_START_PCT < WATER_STOP_PCT,
               "PLANT_WATER_START_PCT must be less than PLANT_WATER_STOP_PCT");

/* cut pump if a single watering run exceeds cutoff (empty tank / loose probe) */
#define PUMP_MAX_RUN_MS    ((uint32_t)CONFIG_PLANT_PUMP_MAX_RUN_MS)

/* if no sample shows up for 3 periods, assume the sensor task is stuck */
#define SAMPLE_TIMEOUT_MS  (READ_INTERVAL_MS * 3)

static const char *TAG = "plant";

static esp_err_t init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition full or version mismatch, erasing");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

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
    ESP_ERROR_CHECK(init_nvs());
    ESP_ERROR_CHECK(moisture_init());
    ESP_ERROR_CHECK(dht22_init(DHT22_GPIO));
    ESP_ERROR_CHECK(watering_init(WATER_START_PCT, WATER_STOP_PCT, PUMP_MAX_RUN_MS));

    int dry = 0, wet = 0;
    moisture_get_calibration(&dry, &wet);
    ESP_LOGI(TAG, "active calibration dry=%d wet=%d", dry, wet);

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
