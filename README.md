# lumicore

RGB LED firmware for the ESP32 and ESP32-S3, built on plain ESP-IDF 6.1 and controlled over HTTP.

The firmware is being moved from PlatformIO/Arduino to ESP-IDF. [docs/DESIGN.md](docs/DESIGN.md)
has the design, the milestones, and what is deferred.

## Build

Install [ESP-IDF 6.1](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/).
The first build downloads the other dependencies.

```bash
scripts/idf.sh esp32 build                          # or esp32s3
scripts/idf.sh esp32 -p <port> flash monitor
```

`scripts/idf.sh` runs `idf.py` with a separate build directory and `sdkconfig` for each chip.
Set the default LED pin and count with `scripts/idf.sh esp32 menuconfig`, under "Lumicore".

## Licence

[MIT](LICENSE)
