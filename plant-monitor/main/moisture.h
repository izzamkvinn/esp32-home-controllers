#ifndef MOISTURE_H
#define MOISTURE_H

#include "esp_err.h"

/* Capacitive soil moisture sensor v1.2 on GPIO34 (ADC1 channel 6). */

esp_err_t moisture_init(void);

/* Averaged raw ADC reading (0..4095). Higher = drier for this sensor. */
esp_err_t moisture_read_raw(int *out_raw);

#endif /* MOISTURE_H */
