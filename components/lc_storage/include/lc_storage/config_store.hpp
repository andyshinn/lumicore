#pragma once

#include <functional>

#include "esp_err.h"
#include "lc_core/types.hpp"

namespace lumicore {

// Owns NVS init, the LittleFS mount at /fs, and the persisted config and state.
// Setters return at once; a low-priority core-0 task writes them after a few idle seconds.
class ConfigStore {
   public:
    // Never fails because of bad saved values: they are clamped or replaced by defaults.
    esp_err_t begin();

    DeviceConfig config() const;
    LightState state() const;

    // ESP_ERR_INVALID_ARG if a value cannot work (for example a flash or input-only pin).
    esp_err_t set_config(const DeviceConfig& config);
    void set_state(const LightState& state);

    // Called around every flash write so output can pause between frames.
    // acquire returns false on timeout; the write is then retried later.
    void set_flash_gate(std::function<bool()> acquire, std::function<void()> release);

    // Write pending changes now, for use before a restart.
    esp_err_t flush();
};

}  // namespace lumicore
