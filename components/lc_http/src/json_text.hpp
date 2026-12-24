#pragma once

#include <string>
#include <string_view>

// No ESP-IDF calls here, so host tests can build it.
namespace lumicore {

// Makes ArduinoJson's compact output valid JSON whatever its strings contain. ArduinoJson copies
// most control characters and all invalid UTF-8 as they are; both can come from an SSID or from a
// client's own keys. Control characters are escaped, invalid bytes become U+FFFD.
std::string strict_json(std::string_view json);

}  // namespace lumicore
