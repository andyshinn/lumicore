#include "config_codec.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>

#include "ArduinoJson.h"

namespace lumicore {
namespace {

static_assert(pin_use(CONFIG_LC_DEFAULT_LED_PIN) != PinUse::Unusable,
              "LC_DEFAULT_LED_PIN cannot drive LEDs on this chip");
static_assert(CONFIG_LC_DEFAULT_LED_COUNT >= 1 && CONFIG_LC_DEFAULT_LED_COUNT <= kMaxPixels,
              "LC_DEFAULT_LED_COUNT is out of range");

// In enum order.
constexpr const char* kPixelTypes[] = {"ws2812", "sk6812_rgbw", "apa102"};
constexpr const char* kColorOrders[] = {"rgb", "rbg", "grb", "gbr", "brg", "bgr"};

// The limit of both a Wi-Fi network name and an ESP-IDF hostname.
constexpr size_t kMaxNameLength = 32;

bool valid_device_name(const std::string& name) {
    return !name.empty() && name.size() <= kMaxNameLength &&
           std::none_of(name.begin(), name.end(), [](unsigned char c) {
               return c < 0x20 || c == 0x7f;
           });
}

bool valid_hostname(const std::string& name) {
    return !name.empty() && name.size() <= kMaxNameLength && name.front() != '-' &&
           name.back() != '-' && std::all_of(name.begin(), name.end(), [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '-';
           });
}

bool usable(int pin, uint64_t reserved) {
    return pin_use(pin) != PinUse::Unusable && !(reserved >> pin & 1);
}

// Reads fields into a value that already holds its defaults.
class Reader {
   public:
    explicit Reader(const std::string& json) {
        ok_ = deserializeJson(doc_, json) == DeserializationError::Ok;
    }

    bool ok() const {
        return ok_;
    }

    void read(const char* key, bool& out) {
        if (JsonVariantConst value = doc_[key]; check(value.is<bool>())) {
            out = value.as<bool>();
        }
    }

    // Goes through double so that numbers too large for an int are clamped too.
    template <typename T>
    void read(const char* key, T& out, int min, int max) {
        if (JsonVariantConst value = doc_[key]; check(value.is<double>())) {
            const double number = value.as<double>();
            if (!check(std::trunc(number) == number)) {
                return;
            }
            const double limited = std::clamp<double>(number, min, max);
            check(limited == number);
            out = static_cast<T>(limited);
        }
    }

    void read(const char* key, std::string& out, bool (*valid)(const std::string&)) {
        JsonVariantConst value = doc_[key];
        if (!check(value.is<const char*>())) {
            return;
        }
        if (std::string text = value.as<std::string>(); check(valid(text))) {
            out = text;
        }
    }

    template <typename Enum, size_t N>
    void read(const char* key, Enum& out, const char* const (&names)[N]) {
        const std::string text = doc_[key] | "";
        const auto found = std::find(std::begin(names), std::end(names), text);
        if (check(found != std::end(names))) {
            out = static_cast<Enum>(found - std::begin(names));
        }
    }

    bool check(bool valid) {
        ok_ = ok_ && valid;
        return valid;
    }

   private:
    JsonDocument doc_;
    bool ok_ = false;
};

std::string serialize(const JsonDocument& doc) {
    std::string json;
    if (!doc.overflowed()) {
        serializeJson(doc, json);
    }
    return json;
}

}  // namespace

const char* config_error(const DeviceConfig& config, uint64_t reserved) {
    if (!valid_device_name(config.device_name)) {
        return "device_name";
    }
    if (!valid_hostname(config.hostname)) {
        return "hostname";
    }
    if (static_cast<size_t>(config.pixel_type) >= std::size(kPixelTypes)) {
        return "pixel_type";
    }
    if (static_cast<size_t>(config.color_order) >= std::size(kColorOrders)) {
        return "color_order";
    }
    if (!usable(config.data_pin, reserved)) {
        return "data_pin";
    }
    const bool needs_clock = config.pixel_type == PixelType::Apa102;
    if ((needs_clock || config.clock_pin != -1) && !usable(config.clock_pin, reserved)) {
        return "clock_pin";
    }
    if (needs_clock && config.clock_pin == config.data_pin) {
        return "clock_pin";
    }
    if (config.led_count < 1 || config.led_count > kMaxPixels) {
        return "led_count";
    }
    return nullptr;
}

LightState clamped(LightState state) {
    state.target_fps = std::clamp(state.target_fps, kMinFps, kMaxFps);
    return state;
}

bool parse(const std::string& json, DeviceConfig& out, uint64_t reserved) {
    out = {};
    Reader reader(json);
    if (!reader.ok()) {
        return false;
    }
    reader.read("device_name", out.device_name, valid_device_name);
    reader.read("hostname", out.hostname, valid_hostname);
    reader.read("pixel_type", out.pixel_type, kPixelTypes);
    reader.read("color_order", out.color_order, kColorOrders);
    reader.read("data_pin", out.data_pin, -1, 255);
    reader.read("clock_pin", out.clock_pin, -1, 255);
    reader.read("led_count", out.led_count, 1, kMaxPixels);

    if (!reader.check(usable(out.data_pin, reserved))) {
        out.data_pin = DeviceConfig{}.data_pin;
    }
    if (out.clock_pin != -1 && !reader.check(usable(out.clock_pin, reserved))) {
        out.clock_pin = -1;
    }
    // There is no default clock pin, so without a usable one the pixel type cannot be kept.
    if (out.pixel_type == PixelType::Apa102 &&
        !reader.check(out.clock_pin != -1 && out.clock_pin != out.data_pin)) {
        out.pixel_type = DeviceConfig{}.pixel_type;
    }
    return reader.ok();
}

bool parse(const std::string& json, LightState& out) {
    out = {};
    Reader reader(json);
    if (!reader.ok()) {
        return false;
    }
    reader.read("on", out.on);
    reader.read("brightness", out.brightness, 0, 255);
    reader.read("target_fps", out.target_fps, kMinFps, kMaxFps);
    return reader.ok();
}

std::string to_json(const DeviceConfig& config) {
    JsonDocument doc;
    doc["device_name"] = config.device_name;
    doc["hostname"] = config.hostname;
    doc["pixel_type"] = kPixelTypes[static_cast<size_t>(config.pixel_type)];
    doc["color_order"] = kColorOrders[static_cast<size_t>(config.color_order)];
    doc["data_pin"] = config.data_pin;
    doc["clock_pin"] = config.clock_pin;
    doc["led_count"] = config.led_count;
    return serialize(doc);
}

std::string to_json(const LightState& state) {
    JsonDocument doc;
    doc["on"] = state.on;
    doc["brightness"] = state.brightness;
    doc["target_fps"] = state.target_fps;
    return serialize(doc);
}

}  // namespace lumicore
