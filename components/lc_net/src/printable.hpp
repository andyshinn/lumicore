#pragma once

#include <string>

namespace lumicore {

// For logging text that others chose, such as an SSID. The log shares its UART with Improv, so a
// line break and a well-formed frame in a name would look like a reply from the device.
inline std::string printable(std::string text) {
    for (char& c : text) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) {
            c = '?';
        }
    }
    return text;
}

}  // namespace lumicore
