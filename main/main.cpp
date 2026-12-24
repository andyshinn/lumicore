#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "lc_http/http_api.hpp"
#include "lc_light/light.hpp"
#include "lc_net/net.hpp"
#include "lc_storage/config_store.hpp"

using namespace lumicore;

static const char* TAG = "main";
static ConfigStore store;
static Light light;

static httpd_handle_t start_server() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.core_id = 0;
    config.stack_size = 8192;
    config.max_uri_handlers = 32;
    config.lru_purge_enable = true;
    config.uri_match_fn = httpd_uri_match_wildcard;
    httpd_handle_t server = nullptr;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    return server;
}

extern "C" void app_main() {
    ESP_LOGI(TAG, "Lumicore %s", kVersion);
    ESP_ERROR_CHECK(store.begin());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    const DeviceConfig config = store.config();

    // A device that cannot drive its LEDs must still be reachable to fix its config.
    if (esp_err_t err = light.begin(config, store.state()); err != ESP_OK) {
        ESP_LOGE(TAG, "LED output unavailable: %s", esp_err_to_name(err));
    } else {
        store.set_flash_gate([] { return light.pause_for_flash(500); },
                             [] { light.resume_after_flash(); });
    }

    httpd_handle_t server = start_server();
    ESP_ERROR_CHECK(http_api_start(server,
                                   {
                                       .config = [] { return store.config(); },
                                       .state = [] { return store.state(); },
                                       .set_state =
                                           [](const LightState& state) {
                                               light.set_state(state);
                                               store.set_state(state);
                                           },
                                       .stats = [] { return light.stats(); },
                                       .net = net_status,
                                   }));
    ESP_ERROR_CHECK(http_api_install_404(server));

    ESP_ERROR_CHECK(net_start({
        .server = server,
        .device_name = config.device_name,
        .hostname = config.hostname,
        .on_identify = [] { light.identify(); },
        .on_portal_stopped = [server] { http_api_install_404(server); },
    }));
}
