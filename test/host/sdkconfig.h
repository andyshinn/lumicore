#pragma once

// Stand-in for the generated sdkconfig.h. CMake defines the chip.
#if CONFIG_IDF_TARGET_ESP32
#define CONFIG_LC_DEFAULT_LED_PIN 2
#else
#define CONFIG_LC_DEFAULT_LED_PIN 4
#endif
#define CONFIG_LC_DEFAULT_LED_COUNT 100
