#include "lc_http/http_api.hpp"

// Stub: registers nothing.
namespace lumicore {

esp_err_t http_api_start(httpd_handle_t, ApiDeps) {
    return ESP_OK;
}
esp_err_t http_api_install_404(httpd_handle_t) {
    return ESP_OK;
}

}  // namespace lumicore
