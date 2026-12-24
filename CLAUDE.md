# CLAUDE.md

Lumicore is LED firmware for dual-core ESP32 boards (classic ESP32 and ESP32-S3), on plain
ESP-IDF 6.1. No PlatformIO and no Arduino core.

`docs/DESIGN.md` is the source of truth for decisions, architecture and milestones. Read the
sections you touch, and update it when a decision changes.

## Commands

```bash
scripts/idf.sh esp32 build            # or esp32s3; activates ESP-IDF if needed
scripts/idf.sh esp32 size-components
scripts/lint.sh                       # clang-format check
cmake -S test/host -B build_host && cmake --build build_host && ctest --test-dir build_host --output-on-failure
scripts/with-board.sh scripts/idf.sh esp32 -p /dev/cu.usbserial-410 flash
```

- Both chips must build before work is done.
- Build one chip at a time the first time: both share `managed_components/`.
- Always use `scripts/with-board.sh` for the test board, because other threads share it. Keep each
  hold short. `idf.py monitor` needs a TTY; read the port from a script instead.
- Flexifi is pinned by SHA in `components/lc_net/idf_component.yml`. To try a local checkout, add
  `override_path` there; do not commit that.

## Layout

- `main/`: startup, and the only place components are connected to each other
- `components/lc_*`: one public header each (DESIGN.md §5.0)
- `partitions/`, `sdkconfig.defaults*`: per-chip settings. `sdkconfig.<chip>` is generated; do not commit it.
- `dependencies.lock.<chip>`: commit these

## Rules

- The render task runs on core 1. It never takes a mutex, touches flash, or allocates per frame.
- Flash writes never happen in a request handler, and go through the flash gate (DESIGN.md §5.4).
- A bad saved value must never stop the device from booting: clamp it.
- Log with `ESP_LOGx`. Never log Wi-Fi passwords.
- Test board: QuinLED ESP32 v4, classic ESP32, 4 MB flash.
