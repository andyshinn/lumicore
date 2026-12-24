#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "lc_core/types.hpp"

// No ESP-IDF calls here, so host tests can build it.
namespace lumicore {

struct ApiError {
    const char* status;  // HTTP status line
    const char* code;    // stable, for programs
    std::string message;
    std::optional<std::string> key = std::nullopt;  // the offending field, if there is one
};

// Applies a PATCH /state body. On error `state` is unchanged.
std::optional<ApiError> apply_state_patch(std::string_view body, LightState& state);

}  // namespace lumicore
