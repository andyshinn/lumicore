#pragma once

#include <functional>
#include <string>

#include "esp_err.h"
#include "esp_http_server.h"
#include "lc_core/types.hpp"

namespace lumicore {

struct NetOptions {
    httpd_handle_t server = nullptr;  // shared with the HTTP API; the portal adds its routes to it
    std::string device_name;
    std::string hostname;
    std::function<void()> on_identify;        // Improv "identify"
    std::function<void()> on_portal_stopped;  // restore the API's 404 handler here
};

// Brings up Wi-Fi: saved networks first, then the setup portal and Improv over serial.
// Starts mDNS once connected and reconnects with backoff. Returns without waiting for a link.
esp_err_t net_start(NetOptions options);
NetStatus net_status();

}  // namespace lumicore
