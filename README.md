# esp32-home-controllers

Small ESP32 controller projects for around the house, written in C on top of
ESP-IDF. Each folder is a standalone ESP-IDF project.

## Projects

| Folder | What it does | Status |
|---|---|---|
| [`plant-monitor`](plant-monitor) | Reads soil moisture and (eventually) waters the plant with a small pump | 🚧 in progress |

More coming.

## Building

Tested with ESP-IDF v5.2 on an ESP32-DevKitC (ESP32-WROOM-32).

```sh
cd plant-monitor
idf.py set-target esp32
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```
