#pragma once

#include <cstdint>
#include <string>

#include "sdkconfig.h"

// Shared value types. Plain data only: no ESP-IDF calls, so host tests can include this.
namespace lumicore {

inline constexpr char kVersion[] = "0.1.0";
inline constexpr uint16_t kMaxPixels = 1000;
inline constexpr uint16_t kMinFps = 1;
inline constexpr uint16_t kMaxFps = 240;

enum class PixelType : uint8_t { Ws2812, Sk6812Rgbw, Apa102 };
enum class ColorOrder : uint8_t { Rgb, Rbg, Grb, Gbr, Brg, Bgr };

// Persisted. Lane changes take effect after a reboot.
struct DeviceConfig {
    std::string device_name = "Lumicore";
    std::string hostname = "lumicore";
    PixelType pixel_type = PixelType::Ws2812;
    ColorOrder color_order = ColorOrder::Grb;
    int data_pin = CONFIG_LC_DEFAULT_LED_PIN;
    int clock_pin = -1;  // APA102 only
    uint16_t led_count = CONFIG_LC_DEFAULT_LED_COUNT;
    bool operator==(const DeviceConfig&) const = default;
};

// Persisted, and changeable while running.
struct LightState {
    bool on = true;
    uint8_t brightness = 128;
    uint16_t target_fps = 60;
    bool operator==(const LightState&) const = default;
};

struct LightStats {
    float fps = 0;
    uint32_t render_us = 0;    // last frame, computing pixels
    uint32_t wire_us = 0;      // last frame, output until the driver is ready again
    uint32_t max_late_us = 0;  // worst lateness since boot
};

struct NetStatus {
    bool connected = false;
    bool portal_active = false;
    std::string ssid;
    std::string ip;
    std::string hostname;
};

}  // namespace lumicore
