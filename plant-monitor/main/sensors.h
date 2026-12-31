#ifndef SENSORS_H
#define SENSORS_H

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_err.h"

/* one snapshot of everything the sensor task read in a cycle */
typedef struct {
    int64_t timestamp_us;

    bool soil_ok;
    int soil_raw;
    int soil_pct;

    bool air_ok;
    float temperature_c;
    float humidity_pct;
} sensor_sample_t;

/*
 * Starts the sensor task. Samples are pushed into a small queue every
 * interval_ms; if the consumer falls behind the oldest sample is dropped.
 * moisture_init() and dht22_init() must already have been called.
 */
esp_err_t sensors_start(uint32_t interval_ms, QueueHandle_t *out_queue);

#endif /* SENSORS_H */
