#include <cstdio>
#include <set>
#include <string>

#include "config_codec.hpp"
#include "saved.hpp"

using namespace lumicore;

static int failures = 0;

#define CHECK(condition)                                                   \
    do {                                                                   \
        if (!(condition)) {                                                \
            printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

#if CONFIG_IDF_TARGET_ESP32
static const std::set<int> kUnusable =
    {6, 7, 8, 9, 10, 11, 24, 28, 29, 30, 31, 34, 35, 36, 37, 38, 39};
static const std::set<int> kStrapping = {0, 2, 5, 12, 15};
static constexpr int kLastPin = 39;
#else
static const std::set<int> kUnusable = {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
static const std::set<int> kStrapping = {0, 3, 45, 46};
static constexpr int kLastPin = 48;
#endif

static DeviceConfig apa102() {
    DeviceConfig config;
    config.device_name = "Küche \"links\"";
    config.hostname = "kitchen-1";
    config.pixel_type = PixelType::Apa102;
    config.color_order = ColorOrder::Bgr;
    config.data_pin = 13;
    config.clock_pin = 14;
    config.led_count = 300;
    return config;
}

static void test_pins() {
    for (int pin = -2; pin <= 260; ++pin) {
        const bool usable = pin >= 0 && pin <= kLastPin && !kUnusable.contains(pin);
        const PinUse expected = !usable                    ? PinUse::Unusable
                                : kStrapping.contains(pin) ? PinUse::Strapping
                                                           : PinUse::Ok;
        CHECK(pin_use(pin) == expected);

        DeviceConfig config;
        config.data_pin = pin;
        CHECK((config_error(config) == nullptr) == usable);

        DeviceConfig loaded;
        CHECK(parse(to_json(config), loaded) == usable);
        CHECK(loaded.data_pin == (usable ? pin : CONFIG_LC_DEFAULT_LED_PIN));
    }
}

static std::string error_of(const DeviceConfig& config) {
    const char* key = config_error(config);
    return key ? key : "";
}

template <typename Change>
static std::string error_after(Change change) {
    DeviceConfig config = apa102();
    change(config);
    return error_of(config);
}

static void test_config_error() {
    CHECK(error_of({}) == "");
    CHECK(error_of(apa102()) == "");
    CHECK(error_after([](auto& c) { c.device_name = ""; }) == "device_name");
    CHECK(error_after([](auto& c) { c.device_name = std::string(33, 'a'); }) == "device_name");
    CHECK(error_after([](auto& c) { c.device_name = std::string(32, 'a'); }) == "");
    CHECK(error_after([](auto& c) { c.device_name = "a\nb"; }) == "device_name");
    for (const char* bad : {"", "-a", "a-", "a b", "a.b", "a_b", "k\xc3\xbc"}) {
        CHECK(error_after([&](auto& c) { c.hostname = bad; }) == "hostname");
    }
    CHECK(error_after([](auto& c) { c.hostname = std::string(33, 'a'); }) == "hostname");
    CHECK(error_after([](auto& c) { c.pixel_type = PixelType(3); }) == "pixel_type");
    CHECK(error_after([](auto& c) { c.color_order = ColorOrder(6); }) == "color_order");
    CHECK(error_after([](auto& c) { c.clock_pin = -1; }) == "clock_pin");
    CHECK(error_after([](auto& c) { c.clock_pin = c.data_pin; }) == "clock_pin");
    CHECK(error_after([](auto& c) { c.led_count = 0; }) == "led_count");
    CHECK(error_after([](auto& c) { c.led_count = kMaxPixels; }) == "");
    CHECK(error_after([](auto& c) { c.led_count = kMaxPixels + 1; }) == "led_count");
}

static void test_round_trip() {
    for (int type = 0; type < 3; ++type) {
        for (int order = 0; order < 6; ++order) {
            DeviceConfig config = apa102();
            config.pixel_type = PixelType(type);
            config.color_order = ColorOrder(order);
            DeviceConfig loaded;
            CHECK(parse(to_json(config), loaded));
            CHECK(loaded == config);
        }
    }
    const LightState state{.on = false, .brightness = 0, .target_fps = 42};
    LightState loaded;
    CHECK(parse(to_json(state), loaded));
    CHECK(loaded == state);
}

static void test_broken_files() {
    const std::string whole = to_json(apa102());
    for (size_t length = 0; length < whole.size(); ++length) {
        DeviceConfig config = apa102();
        CHECK(!parse(whole.substr(0, length), config));
        CHECK(config == DeviceConfig{});
    }
    for (const char* text : {"null", "5", "[]", "[1,2]", "\"x\"", "{}", "\xff\xff\xff\xff"}) {
        DeviceConfig config = apa102();
        LightState state{.on = false, .brightness = 1, .target_fps = 2};
        CHECK(!parse(text, config));
        CHECK(config == DeviceConfig{});
        CHECK(!parse(text, state));
        CHECK(state == LightState{});
    }
}

// Each bad field is repaired alone, and the result is always a config the device accepts.
static void test_repair_per_field() {
    DeviceConfig config;
    CHECK(!parse(R"({"device_name":7,"hostname":"bad host","pixel_type":"neon","color_order":2,
                     "data_pin":13,"clock_pin":-1,"led_count":5000})",
                 config));
    DeviceConfig expected;
    expected.data_pin = 13;
    expected.led_count = kMaxPixels;
    CHECK(config == expected);

    for (const char* count : {"0", "-1", "-1e300"}) {
        CHECK(!parse(std::string(R"({"led_count":)") + count + "}", config));
        CHECK(config.led_count == 1);
    }
    for (const char* count : {"65537", "4294967297", "1e300"}) {
        CHECK(!parse(std::string(R"({"led_count":)") + count + "}", config));
        CHECK(config.led_count == kMaxPixels);
    }
    for (const char* count : {"13.9", "-0.5", "1000.5", "true", "null", "\"12\"", "{}"}) {
        CHECK(!parse(std::string(R"({"led_count":)") + count + "}", config));
        CHECK(config.led_count == CONFIG_LC_DEFAULT_LED_COUNT);
    }

    for (const char* clock : {"-1", "13", "28", "99", "14.5", "\"14\""}) {
        const std::string json =
            std::string(R"({"pixel_type":"apa102","data_pin":13,"clock_pin":)") + clock + "}";
        CHECK(!parse(json, config));
        CHECK(config.pixel_type == PixelType::Ws2812);
        CHECK(config.data_pin == 13);
        CHECK(config_error(config) == nullptr);
    }
}

static void test_reserved_pins() {
    const DeviceConfig config = apa102();
    const std::string json = to_json(config);
    DeviceConfig loaded;

    CHECK(config_error(config, 1ULL << 15) == nullptr);
    CHECK(parse(json, loaded, 1ULL << 15));
    CHECK(loaded == config);

    CHECK(std::string(config_error(config, 1ULL << 13)) == "data_pin");
    CHECK(!parse(json, loaded, 1ULL << 13));
    CHECK(loaded.data_pin == CONFIG_LC_DEFAULT_LED_PIN);
    CHECK(loaded.pixel_type == PixelType::Apa102 && loaded.clock_pin == 14);

    CHECK(std::string(config_error(config, 1ULL << 14)) == "clock_pin");
    CHECK(!parse(json, loaded, 1ULL << 14));
    CHECK(loaded.pixel_type == PixelType::Ws2812 && loaded.clock_pin == -1);
}

static void test_dirty_tracking() {
    Saved<int> saved{"", ""};
    CHECK(saved.set(0));
    CHECK(saved.dirty);    // nothing on flash yet, so even the default is written
    CHECK(!saved.set(0));  // already waiting to be written
    CHECK(saved.dirty);
    saved.written(0);
    CHECK(!saved.dirty);

    CHECK(saved.set(200));
    CHECK(!saved.set(200));
    CHECK(saved.dirty);
    CHECK(saved.set(100));
    CHECK(!saved.set(0));
    CHECK(!saved.dirty);

    // Set back to the old value while 200 is being written.
    saved.written(200);
    CHECK(saved.dirty);
    saved.written(0);
    CHECK(!saved.dirty);
}

static void test_state_clamping() {
    LightState fraction;
    CHECK(!parse(R"({"on":true,"brightness":99.5,"target_fps":30})", fraction));
    CHECK((fraction == LightState{.on = true, .brightness = 128, .target_fps = 30}));

    LightState state;
    CHECK(!parse(R"({"on":false,"brightness":300,"target_fps":0})", state));
    CHECK((state == LightState{.on = false, .brightness = 255, .target_fps = kMinFps}));
    CHECK(!parse(R"({"on":1,"brightness":-1,"target_fps":100000})", state));
    CHECK((state == LightState{.on = true, .brightness = 0, .target_fps = kMaxFps}));
    CHECK(clamped({.target_fps = 0}).target_fps == kMinFps);
    CHECK(clamped({.target_fps = 65535}).target_fps == kMaxFps);
}

int main() {
    test_pins();
    test_config_error();
    test_round_trip();
    test_broken_files();
    test_repair_per_field();
    test_reserved_pins();
    test_dirty_tracking();
    test_state_clamping();
    printf("%s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
