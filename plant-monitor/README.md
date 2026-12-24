# plant-monitor

Keeps an eye on a potted plant. Right now it only reads the soil moisture
sensor and prints the raw value over serial.

## Wiring

| Part | ESP32 pin |
|---|---|
| Capacitive soil sensor AOUT | GPIO34 |
| Sensor VCC | 3V3 |
| Sensor GND | GND |

## Todo

- [x] read soil sensor
- [ ] calibrate dry / wet and show %
- [ ] relay + mini pump
- [ ] DHT22 temperature / humidity
