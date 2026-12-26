#ifndef RELAY_H
#define RELAY_H

#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_err.h"

/*
 * Single channel relay module driving the 5V mini pump.
 * Most of the cheap blue relay boards are active-low (IN pulled low = relay on).
 */

esp_err_t relay_init(gpio_num_t pin, bool active_low);
esp_err_t relay_set(bool on);
bool relay_is_on(void);

#endif /* RELAY_H */
