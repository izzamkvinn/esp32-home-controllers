# plant-monitor

Keeps an eye on a potted plant. Right now it reads the soil moisture sensor
and prints the moisture % over serial.

## Wiring

| Part | ESP32 pin |
|---|---|
| Capacitive soil sensor AOUT | GPIO34 |
| Sensor VCC | 3V3 |
| Sensor GND | GND |
| Relay IN (5V mini pump, active-low) | GPIO26 |
| Relay VCC / GND | 5V / GND |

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
- [ ] auto-water threshold
- [ ] DHT22 temperature / humidity
