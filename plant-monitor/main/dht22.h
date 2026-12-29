#ifndef DHT22_H
#define DHT22_H

#include "driver/gpio.h"
#include "esp_err.h"

typedef struct {
    float temperature_c;
    float humidity_pct;
} dht22_reading_t;

/*
 * Bit-banged single-wire driver for DHT22 / AM2302.
 * Expects a 4.7k - 10k pull-up resistor on the data line.
 */
esp_err_t dht22_init(gpio_num_t pin);
esp_err_t dht22_read(dht22_reading_t *out);

#endif /* DHT22_H */
