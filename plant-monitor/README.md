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

## Calibration

Default values are from my sensor (`moisture.c`):

- dry (in air): ~2870
- wet (in water): ~1260

Yours will probably be a bit different, check the raw value in the serial
log with the sensor in air and in a glass of water, then change
`MOISTURE_DEFAULT_DRY` / `MOISTURE_DEFAULT_WET`.

## Todo

- [x] read soil sensor
- [x] calibrate dry / wet and show %
- [ ] save calibration (NVS)
- [x] relay driver for pump
- [x] auto-water threshold + hysteresis
- [x] pump max-run safety timeout
- [x] DHT22 temperature / humidity
- [x] move sensor reads into their own FreeRTOS task
- [ ] menuconfig options for pins / thresholds
