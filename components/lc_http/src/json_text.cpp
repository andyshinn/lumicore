#include "json_text.hpp"

#include <cstdio>

namespace lumicore {
namespace {

// Bytes in the character that `text` starts with, or 0 if it is not valid UTF-8.
size_t utf8_size(std::string_view text) {
    const auto byte = [&](size_t at) { return static_cast<unsigned char>(text[at]); };
    const unsigned char first = byte(0);
    if (first < 0x80)
        return 1;
    const size_t size = first < 0xC2   ? 0
                        : first < 0xE0 ? 2
                        : first < 0xF0 ? 3
                        : first < 0xF5 ? 4
                                       : 0;
    if (size == 0 || size > text.size())
        return 0;
    for (size_t i = 1; i < size; i++) {
        if ((byte(i) & 0xC0) != 0x80)
            return 0;
    }
    // Overlong forms, surrogates, and values above U+10FFFF.
    const unsigned char second = byte(1);
    if ((first == 0xE0 && second < 0xA0) || (first == 0xED && second > 0x9F) ||
        (first == 0xF0 && second < 0x90) || (first == 0xF4 && second > 0x8F))
        return 0;
    return size;
}

}  // namespace

std::string strict_json(std::string_view json) {
    std::string out;
    out.reserve(json.size());
    while (!json.empty()) {
        const auto c = static_cast<unsigned char>(json.front());
        size_t size = utf8_size(json);
        if (size == 0) {
            out += "\xEF\xBF\xBD";
            size = 1;
        } else if (c < 0x20) {  // only inside strings, because the output is compact
            char escaped[7];
            snprintf(escaped, sizeof(escaped), "\\u%04x", c);
            out += escaped;
        } else {
            out += json.substr(0, size);
        }
        json.remove_prefix(size);
    }
    return out;
}

}  // namespace lumicore
