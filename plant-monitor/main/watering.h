#ifndef WATERING_H
#define WATERING_H

#include "esp_err.h"

/*
 * Hysteresis controller for the water pump:
 * - starts watering when moisture drops to or below start_pct
 * - keeps running until moisture reaches or exceeds stop_pct
 */

esp_err_t watering_init(int start_pct, int stop_pct);
esp_err_t watering_update(int moisture_pct);

#endif /* WATERING_H */
