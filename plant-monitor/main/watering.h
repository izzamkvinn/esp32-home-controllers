#ifndef WATERING_H
#define WATERING_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * Hysteresis controller for the water pump:
 * - starts watering when moisture drops to or below start_pct
 * - keeps running until moisture reaches or exceeds stop_pct
 * - cuts power and latches a fault if a single run exceeds max_run_ms
 */

esp_err_t watering_init(int start_pct, int stop_pct, uint32_t max_run_ms);
esp_err_t watering_update(int moisture_pct);
bool watering_is_faulted(void);
void watering_clear_fault(void);

#endif /* WATERING_H */
