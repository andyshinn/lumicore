#include "state_patch.hpp"

#include <ArduinoJson.h>

namespace lumicore {
namespace {

constexpr char kBadRequest[] = "400 Bad Request";

// Tracks how much was parsed, because ArduinoJson ignores anything after the first value.
struct BodyReader {
    std::string_view rest;

    int read() {
        if (rest.empty())
            return -1;
        const auto c = static_cast<unsigned char>(rest.front());
        rest.remove_prefix(1);
        return c;
    }
    size_t readBytes(char* out, size_t size) {
        const size_t n = rest.copy(out, size);
        rest.remove_prefix(n);
        return n;
    }
};

// With its length, because a key can contain an escaped NUL.
std::string key_text(JsonPairConst field) {
    return {field.key().c_str(), field.key().size()};
}

template <typename T>
std::optional<ApiError> read_int(JsonPairConst field, int lo, int hi, T& out) {
    const JsonVariantConst value = field.value();
    if (!value.is<int64_t>() && !value.is<uint64_t>())
        return ApiError{kBadRequest, "invalid_type", "must be an integer", key_text(field)};
    // A value too large for int64_t reads as 0 from as<int64_t>(), so test the type too.
    const int64_t number = value.as<int64_t>();
    if (!value.is<int64_t>() || number < lo || number > hi)
        return ApiError{kBadRequest,
                        "out_of_range",
                        "must be from " + std::to_string(lo) + " to " + std::to_string(hi),
                        key_text(field)};
    out = static_cast<T>(number);
    return std::nullopt;
}

}  // namespace

std::optional<ApiError> apply_state_patch(std::string_view body, LightState& state) {
    JsonDocument doc;
    BodyReader reader{body};
    const DeserializationError err = deserializeJson(doc, reader);
    if (err == DeserializationError::EmptyInput)
        return ApiError{kBadRequest, "empty_body", "request body is empty"};
    if (err == DeserializationError::NoMemory)
        return ApiError{"503 Service Unavailable", "out_of_memory", "not enough memory"};
    if (err)
        return ApiError{kBadRequest,
                        "invalid_json",
                        std::string("body is not valid JSON: ") + err.c_str()};
    if (!doc.is<JsonObjectConst>())
        return ApiError{kBadRequest, "invalid_type", "body must be a JSON object"};
    if (reader.rest.find_first_not_of(" \t\r\n") != std::string_view::npos)
        return ApiError{kBadRequest, "invalid_json", "unexpected data after the JSON object"};

    LightState next = state;
    for (JsonPairConst field : doc.as<JsonObjectConst>()) {
        std::optional<ApiError> error;
        if (field.key() == "on") {
            if (field.value().is<bool>())
                next.on = field.value().as<bool>();
            else
                error = ApiError{kBadRequest, "invalid_type", "must be true or false", "on"};
        } else if (field.key() == "brightness") {
            error = read_int(field, 0, 255, next.brightness);
        } else if (field.key() == "target_fps") {
            error = read_int(field, kMinFps, kMaxFps, next.target_fps);
        } else {
            error = ApiError{kBadRequest, "unknown_key", "unknown field", key_text(field)};
        }
        if (error)
            return error;
    }
    state = next;
    return std::nullopt;
}

}  // namespace lumicore
