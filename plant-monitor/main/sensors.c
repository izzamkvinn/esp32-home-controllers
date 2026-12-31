#include "sensors.h"

#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "dht22.h"
#include "moisture.h"

#define SENSOR_QUEUE_LEN     4
#define SENSOR_TASK_STACK    4096
#define SENSOR_TASK_PRIO     5

static const char *TAG = "sensors";

static QueueHandle_t s_queue = NULL;
static uint32_t s_interval_ms = 2000;

static void push_sample(const sensor_sample_t *sample)
{
    if (xQueueSend(s_queue, sample, 0) == pdTRUE) {
        return;
    }

    /* queue full: consumer is stuck or slow, drop the oldest so the
     * control loop always gets the freshest data when it catches up */
    sensor_sample_t dropped;
    (void)xQueueReceive(s_queue, &dropped, 0);
    if (xQueueSend(s_queue, sample, 0) != pdTRUE) {
        ESP_LOGW(TAG, "failed to queue sample");
    } else {
        ESP_LOGW(TAG, "queue full, dropped oldest sample");
    }
}

static void sensor_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        sensor_sample_t s = {0};
        s.timestamp_us = esp_timer_get_time();

        s.soil_ok = (moisture_read_raw(&s.soil_raw) == ESP_OK &&
                     moisture_read_percent(&s.soil_pct) == ESP_OK);

        dht22_reading_t air = {0};
        esp_err_t err = dht22_read(&air);
        if (err == ESP_OK) {
            s.air_ok = true;
            s.temperature_c = air.temperature_c;
            s.humidity_pct = air.humidity_pct;
        } else {
            ESP_LOGD(TAG, "dht22 read failed (%s)", esp_err_to_name(err));
        }

        push_sample(&s);

        /* vTaskDelayUntil keeps the period steady even though the
         * DHT22 read takes a few ms */
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(s_interval_ms));
    }
}

esp_err_t sensors_start(uint32_t interval_ms, QueueHandle_t *out_queue)
{
    if (out_queue == NULL || interval_ms == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_queue != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    s_interval_ms = interval_ms;
    s_queue = xQueueCreate(SENSOR_QUEUE_LEN, sizeof(sensor_sample_t));
    if (s_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }

    BaseType_t ok = xTaskCreate(sensor_task, "sensors", SENSOR_TASK_STACK,
                                NULL, SENSOR_TASK_PRIO, NULL);
    if (ok != pdPASS) {
        vQueueDelete(s_queue);
        s_queue = NULL;
        return ESP_ERR_NO_MEM;
    }

    // TODO: pin to core 1 once wifi is added so radio IRQs stay off this core
    *out_queue = s_queue;
    ESP_LOGI(TAG, "sensor task started, interval %u ms", (unsigned)interval_ms);
    return ESP_OK;
}
