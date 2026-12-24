#pragma once

// Included before every FastLED source file (see CMakeLists.txt). FastLED 3.10.10 defines FL_IRAM
// as nothing on ESP32 when fl/stl/compiler_control.h is included first, which leaves its RMT
// interrupt code in flash. ESP-IDF then refuses it, because CONFIG_RMT_TX_ISR_CACHE_SAFE is set.
#include "esp_attr.h"
#define FL_IRAM IRAM_ATTR
