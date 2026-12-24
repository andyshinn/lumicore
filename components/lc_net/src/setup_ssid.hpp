#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace lumicore {

// "<name>-Setup-XXXX". An SSID holds 32 bytes, so a long name is cut between UTF-8 characters.
inline std::string setup_ssid(std::string_view name, const uint8_t (&mac)[6]) {
    char suffix[12];
    snprintf(suffix, sizeof(suffix), "-Setup-%02X%02X", mac[4], mac[5]);
    size_t length = 32 - (sizeof(suffix) - 1);
    if (name.size() <= length) {
        length = name.size();
    } else {
        while (length > 0 && (static_cast<uint8_t>(name[length]) & 0xC0) == 0x80) {
            --length;
        }
    }
    return std::string(name.substr(0, length)) + suffix;
}

}  // namespace lumicore
