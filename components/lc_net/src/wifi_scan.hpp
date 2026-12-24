#pragma once

#include <vector>

#include "esp_err.h"
#include "esp_wifi.h"

namespace lumicore {

// Call once, after Wi-Fi is initialized.
esp_err_t wifi_scan_init();

// Scans and waits for the result, strongest first. Waits up to 5 s for the portal's scan or a
// connection attempt to end, then returns ESP_ERR_WIFI_STATE. For one task only.
esp_err_t wifi_scan(std::vector<wifi_ap_record_t>& results);

}  // namespace lumicore
