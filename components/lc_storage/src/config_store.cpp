#include "lc_storage/config_store.hpp"

#include "nvs_flash.h"

// Stub: compiles and serves defaults only.
namespace lumicore {

esp_err_t ConfigStore::begin() {
    return nvs_flash_init();
}
DeviceConfig ConfigStore::config() const {
    return {};
}
LightState ConfigStore::state() const {
    return {};
}
esp_err_t ConfigStore::set_config(const DeviceConfig&) {
    return ESP_ERR_NOT_SUPPORTED;
}
void ConfigStore::set_state(const LightState&) {}
void ConfigStore::set_flash_gate(std::function<bool()>, std::function<void()>) {}
esp_err_t ConfigStore::flush() {
    return ESP_OK;
}

}  // namespace lumicore
