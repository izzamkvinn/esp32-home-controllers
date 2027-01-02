# plant-monitor

Keeps an eye on a potted plant. Reads the soil moisture sensor and switches
a small 5V water pump with hysteresis (starts at <= 30%, stops at >= 55%),
with a 15-second max-run safety lockout in case the reservoir runs dry or
the probe slips out of the soil.

## Wiring

| Part | ESP32 pin |
|---|---|
| Capacitive soil sensor AOUT | GPIO34 |
| Sensor VCC | 3V3 |
| Sensor GND | GND |
| Relay IN (5V mini pump, active-low) | GPIO26 |
| Relay VCC / GND | 5V / GND |
| DHT22 DATA (4.7k pull-up to 3V3) | GPIO4 |
| DHT22 VCC / GND | 3V3 / GND |

## Configuration & Calibration

Pins, polling interval, watering thresholds, and pump safety timeout live
under `idf.py menuconfig` -> `Plant Monitor Configuration`.

Default soil calibration values (measured on my v1.2 sensor):

- dry (in air): ~2870 (`PLANT_SOIL_DRY_RAW`)
- wet (in water): ~1260 (`PLANT_SOIL_WET_RAW`)

Yours will probably be a bit different: check the raw value in the serial
log with the sensor in air and in a glass of water, then set them in
`idf.py menuconfig` or via `moisture_set_calibration()` (which saves both
points to NVS under the `plant_cal` namespace so they persist across
reboots).

## Todo

- [x] read soil sensor
- [x] calibrate dry / wet and show %
- [x] save calibration (NVS)
- [x] relay driver for pump
- [x] auto-water threshold + hysteresis
- [x] pump max-run safety timeout
- [x] DHT22 temperature / humidity
- [x] move sensor reads into their own FreeRTOS task
- [x] menuconfig options for pins / thresholds
- [ ] status LED blink patterns
