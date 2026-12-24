#include "lc_light/light.hpp"

#include "FastLED.h"

// Stub: compiles only.
namespace lumicore {

esp_err_t Light::begin(const DeviceConfig&, const LightState&) {
    return ESP_ERR_NOT_SUPPORTED;
}
void Light::set_state(const LightState&) {}
LightState Light::state() const {
    return {};
}
LightStats Light::stats() const {
    return {};
}
void Light::identify() {}
bool Light::pause_for_flash(uint32_t) {
    return true;
}
void Light::resume_after_flash() {}

}  // namespace lumicore
