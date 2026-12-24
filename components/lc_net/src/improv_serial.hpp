#pragma once

#include <string>

#include "esp_err.h"
#include "flexifi.hpp"

// Improv Wi-Fi over UART0, which is also the log console.
namespace lumicore {

// `wifi` is null if Wi-Fi could not start; Improv then reports provisioning as stopped.
// It must stay valid forever.
esp_err_t improv_serial_start(std::string device_name, flexifi::Flexifi* wifi);

// Forward Flexifi's results here. They are ignored unless Improv asked for that network.
void improv_serial_connected(const std::string& ssid);
void improv_serial_connect_failed(const std::string& ssid);

}  // namespace lumicore
