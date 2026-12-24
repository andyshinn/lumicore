#pragma once

#include <cstdint>
#include <string>

#include "lc_core/types.hpp"

// JSON and validation for the saved values. No ESP-IDF calls, so host tests build this too.
namespace lumicore {

enum class PinUse { Ok, Strapping, Unusable };

// Whether a pin can drive an LED line on this chip (DESIGN.md §4.5).
constexpr PinUse pin_use(int pin) {
#if CONFIG_IDF_TARGET_ESP32
    // Not on the chip: 24, 28-31. Flash: 6-11. Input only: 34-39.
    if (pin < 0 || pin > 33 || (pin >= 6 && pin <= 11) || pin == 24 || (pin >= 28 && pin <= 31)) {
        return PinUse::Unusable;
    }
    const bool strapping = pin == 0 || pin == 2 || pin == 5 || pin == 12 || pin == 15;
#elif CONFIG_IDF_TARGET_ESP32S3
    // USB: 19, 20. Not on the chip: 22-25. Flash: 26-32.
    if (pin < 0 || pin > 48 || pin == 19 || pin == 20 || (pin >= 22 && pin <= 32)) {
        return PinUse::Unusable;
    }
    const bool strapping = pin == 0 || pin == 3 || pin == 45 || pin == 46;
#else
#error "No pin rules for this chip"
#endif
    return strapping ? PinUse::Strapping : PinUse::Ok;
}

// In both functions below, reserved is a bit mask of pins this board needs for something else.

// The JSON key of the first value that cannot work, or nullptr if all can.
const char* config_error(const DeviceConfig& config, uint64_t reserved = 0);
// Always produce usable values: whole numbers are clamped, anything else falls back to its default.
// False if the text did not hold a complete set of valid values.
bool parse(const std::string& json, DeviceConfig& out, uint64_t reserved = 0);
bool parse(const std::string& json, LightState& out);

LightState clamped(LightState state);

// Empty if out of memory.
std::string to_json(const DeviceConfig& config);
std::string to_json(const LightState& state);

}  // namespace lumicore
