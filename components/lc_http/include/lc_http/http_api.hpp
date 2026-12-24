#pragma once

#include <functional>

#include "esp_err.h"
#include "esp_http_server.h"
#include "lc_core/types.hpp"

namespace lumicore {

// The API reaches the rest of the firmware only through these. All must be set.
struct ApiDeps {
    std::function<DeviceConfig()> config;
    std::function<LightState()> state;
    std::function<void(const LightState&)> set_state;
    std::function<LightStats()> stats;
    std::function<NetStatus()> net;
};

// Registers the /api/v1 routes on a running server. Does not own the server.
// "/" belongs to the setup portal while it is active, so it is not registered here.
esp_err_t http_api_start(httpd_handle_t server, ApiDeps deps);

// Installs the JSON 404 handler. The setup portal replaces it while active (it redirects
// unknown URLs to itself), so call this again when the portal stops.
// Safe from any task: it is queued to the server task, and the result says only whether that
// worked.
esp_err_t http_api_install_404(httpd_handle_t server);

}  // namespace lumicore
