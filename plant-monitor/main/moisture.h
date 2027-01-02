#ifndef MOISTURE_H
#define MOISTURE_H

#include "esp_err.h"

/* Capacitive soil moisture sensor v1.2 on ADC1 (default GPIO34 / channel 6). */

esp_err_t moisture_init(void);

/* Averaged raw ADC reading (0..4095). Higher = drier for this sensor. */
esp_err_t moisture_read_raw(int *out_raw);

/* Moisture in percent (0 = bone dry, 100 = in water), based on calibration. */
esp_err_t moisture_read_percent(int *out_pct);

/* Raw values in open air (dry) and submerged in water (wet); persisted in NVS. */
esp_err_t moisture_set_calibration(int dry_raw, int wet_raw);
esp_err_t moisture_reset_calibration(void);
void moisture_get_calibration(int *dry_raw, int *wet_raw);

#endif /* MOISTURE_H */
