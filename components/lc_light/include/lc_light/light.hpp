#pragma once

#include "esp_err.h"
#include "lc_core/types.hpp"

namespace lumicore {

// Owns the render task (core 1) and the LED output. FastLED stays private to this component.
// All methods except begin() are safe to call from any task.
class Light {
   public:
    esp_err_t begin(const DeviceConfig& config, const LightState& state);

    void set_state(const LightState& state);
    LightState state() const;
    LightStats stats() const;

    // Blink so a person can find the device. Returns at once.
    void identify();

    // Finish the frame in flight and hold the next one. False on timeout, and then
    // resume_after_flash() must not be called.
    bool pause_for_flash(uint32_t timeout_ms);
    void resume_after_flash();
};

}  // namespace lumicore
