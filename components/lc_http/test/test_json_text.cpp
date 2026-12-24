#include <ArduinoJson.h>

#include <cstdio>
#include <string>

#include "json_text.hpp"

using namespace lumicore;

static int failures = 0;

// Serializes `value` as the API does.
static void expect(const std::string& value, const std::string& want) {
    JsonDocument doc;
    doc["k"] = value;
    std::string raw;
    serializeJson(doc, raw);
    const std::string got = strict_json(raw);
    if (got != "{\"k\":\"" + want + "\"}") {
        failures++;
        printf("FAIL want %s, got %s\n", want.c_str(), got.c_str());
    }
}

int main() {
    const std::string bad = "\xEF\xBF\xBD";

    expect("plain \"quoted\" \\", R"(plain \"quoted\" \\)");
    expect("Küche 💡", "Küche 💡");
    expect(std::string("a\0b", 3), R"(a\u0000b)");
    expect(
        "a\x01"
        "b\x1f\n",
        R"(a\u0001b\u001f\n)");
    // No control character may be left as it is.
    for (int c = 0; c < 0x20; c++) {
        JsonDocument doc;
        doc["k"] = std::string(1, static_cast<char>(c));
        std::string raw;
        serializeJson(doc, raw);
        for (const char out : strict_json(raw)) {
            if (static_cast<unsigned char>(out) < 0x20) {
                failures++;
                printf("FAIL control character %d is not escaped\n", c);
            }
        }
    }

    expect("caf\xE9", "caf" + bad);                            // Latin-1
    expect("\xE2\x82", bad + bad);                             // cut short
    expect("\xC0\xAF", bad + bad);                             // overlong
    expect("\xED\xA0\x80", bad + bad + bad);                   // surrogate
    expect("\xF4\x90\x80\x80x", bad + bad + bad + bad + "x");  // above U+10FFFF
    expect("\xFF\"", bad + "\\\"");

    printf("%d failed\n", failures);
    return failures != 0;
}
