#include "lc_net/net.hpp"

#include "flexifi.hpp"

// Stub: no network.
namespace lumicore {

esp_err_t net_start(NetOptions) {
    return ESP_OK;
}
NetStatus net_status() {
    return {};
}

}  // namespace lumicore
