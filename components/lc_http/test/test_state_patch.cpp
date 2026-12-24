// clang-format off
// Host test. From the repository root, after any build has fetched managed_components:
//   c++ -std=c++20 -Wall -Icomponents/lc_core/include -Itest/host -DCONFIG_IDF_TARGET_ESP32=1 -Icomponents/lc_http/src -Imanaged_components/bblanchon__arduinojson/src components/lc_http/test/test_state_patch.cpp components/lc_http/src/state_patch.cpp -o /tmp/test_state_patch && /tmp/test_state_patch
// clang-format on
#include <cstdio>
#include <optional>
#include <string>

#include "state_patch.hpp"

using namespace lumicore;

static int failures = 0;

static void check(bool ok, std::string_view body, const std::string& got) {
    if (ok)
        return;
    failures++;
    printf("FAIL %.*s -> %s\n", static_cast<int>(body.size()), body.data(), got.c_str());
}

static const LightState kStart{.on = true, .brightness = 128, .target_fps = 60};

static void accepts(std::string_view body, const LightState& want) {
    LightState state = kStart;
    const auto error = apply_state_patch(body, state);
    check(!error && state == want, body, error ? error->code : "wrong state");
}

static void rejects(std::string_view body,
                    std::string_view code,
                    std::optional<std::string> key = std::nullopt) {
    LightState state = kStart;
    const auto error = apply_state_patch(body, state);
    check(error && error->code == code && error->key == key && state == kStart,
          body,
          error ? std::string(error->code) + " key=" + error->key.value_or("(none)") : "accepted");
}

int main() {
    accepts("{}", kStart);
    accepts(R"({"on":false})", {false, 128, 60});
    accepts(R"({"brightness":0})", {true, 0, 60});
    accepts(R"({"brightness":255})", {true, 255, 60});
    accepts(R"({"target_fps":1})", {true, 128, 1});
    accepts(R"({"target_fps":240})", {true, 128, 240});
    accepts(" {\"on\":false,\"brightness\":7,\"target_fps\":30}\r\n", {false, 7, 30});

    rejects("", "empty_body");
    rejects("  \n", "empty_body");
    rejects("{", "invalid_json");
    rejects("nope", "invalid_json");
    rejects(R"({"on":false}x)", "invalid_json");
    rejects(R"({"on":false}{"on":true})", "invalid_json");
    rejects(R"({"a":[[[[[[[[[[[[1]]]]]]]]]]]]})", "invalid_json");
    rejects("[]", "invalid_type");
    rejects("null", "invalid_type");
    rejects("5", "invalid_type");

    rejects(R"({"on":1})", "invalid_type", "on");
    rejects(R"({"on":null})", "invalid_type", "on");
    rejects(R"({"brightness":"10"})", "invalid_type", "brightness");
    rejects(R"({"brightness":true})", "invalid_type", "brightness");
    rejects(R"({"brightness":10.5})", "invalid_type", "brightness");
    rejects(R"({"target_fps":null})", "invalid_type", "target_fps");
    rejects(R"({"target_fps":{}})", "invalid_type", "target_fps");

    rejects(R"({"brightness":-1})", "out_of_range", "brightness");
    rejects(R"({"brightness":256})", "out_of_range", "brightness");
    rejects(R"({"brightness":4294967296})", "out_of_range", "brightness");
    rejects(R"({"brightness":18446744073709551615})", "out_of_range", "brightness");
    rejects(R"({"target_fps":0})", "out_of_range", "target_fps");
    rejects(R"({"target_fps":241})", "out_of_range", "target_fps");

    rejects(R"({"bri":10})", "unknown_key", "bri");
    rejects(R"({"On":true})", "unknown_key", "On");
    rejects(R"({"":1})", "unknown_key", "");
    rejects(R"({"a\u0000b":1})", "unknown_key", std::string("a\0b", 3));
    rejects(R"({"on\u0000":true})", "unknown_key", std::string("on\0", 3));
    rejects(R"({"brightness":10,"bri":10})", "unknown_key", "bri");
    rejects(R"({"on":false,"brightness":10,"target_fps":0})", "out_of_range", "target_fps");

    printf("%d failed\n", failures);
    return failures != 0;
}
