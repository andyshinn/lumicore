#include "lc_net/net.hpp"

#include <atomic>

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "flexifi.hpp"
#include "improv_serial.hpp"
#include "mdns.h"
#include "setup_ssid.hpp"
#include "wifi_scan.hpp"

namespace lumicore {

namespace {

constexpr char TAG[] = "net";
constexpr uint64_t kPortalTimeoutUs = 5 * 60 * 1'000'000;

struct Net {
    NetOptions options;
    flexifi::Flexifi wifi;
    std::atomic<bool> wifi_ok = false;
    esp_timer_handle_t portal_timer = nullptr;
    bool mdns_ok = false;  // only used on Flexifi's task
};

std::atomic<Net*> instance = nullptr;  // never freed

// Once running, the mDNS component follows address changes and reconnects by itself.
esp_err_t start_mdns(const NetOptions& options) {
    esp_err_t err = mdns_init();
    if (err != ESP_OK) {
        return err;
    }
    mdns_txt_item_t txt[] = {{"version", kVersion}};
    if ((err = mdns_hostname_set(options.hostname.c_str())) != ESP_OK ||
        (err = mdns_instance_name_set(options.device_name.c_str())) != ESP_OK ||
        (err = mdns_service_add(nullptr, "_http", "_tcp", 80, txt, std::size(txt))) != ESP_OK) {
        mdns_free();
    }
    return err;
}

void on_connected(Net& net, const std::string& ssid, const std::string& ip) {
    ESP_LOGI(TAG, "Connected to \"%s\": http://%s/api/v1/info", ssid.c_str(), ip.c_str());
    improv_serial_connected(ssid);
    if (!net.mdns_ok) {
        const esp_err_t err = start_mdns(net.options);
        net.mdns_ok = err == ESP_OK;
        if (net.mdns_ok) {
            ESP_LOGI(TAG, "mDNS name: %s.local", net.options.hostname.c_str());
        } else {
            ESP_LOGE(TAG, "mDNS failed: %s", esp_err_to_name(err));
        }
    }
}

// With no saved network, setup is the only way in, so it stays open.
void on_portal_timeout(void* arg) {
    Net& net = *static_cast<Net*>(arg);
    if (!net.wifi.saved_networks().empty()) {
        net.wifi.stop_portal();
    }
}

esp_err_t start_wifi(Net& net) {
    uint8_t mac[6];
    esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) {
        return err;
    }
    flexifi::Options options;
    options.server = net.options.server;
    options.hostname = net.options.hostname;
    options.ap_ssid = setup_ssid(net.options.device_name, mac);
    options.title = net.options.device_name + " Setup";
    // Flexifi's own timeout is fixed before it has loaded the saved networks, so use a timer.
    options.portal_timeout_ms = 0;
    const esp_timer_create_args_t timer = {
        .callback = on_portal_timeout,
        .arg = &net,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "portal",
        .skip_unhandled_events = true,
    };
    if ((err = esp_timer_create(&timer, &net.portal_timer)) != ESP_OK) {
        return err;
    }

    flexifi::Callbacks callbacks;
    callbacks.portal_started = [&net](const std::string& ssid, const std::string&) {
        ESP_LOGI(TAG, "Setup network: \"%s\"", ssid.c_str());
        esp_timer_start_once(net.portal_timer, kPortalTimeoutUs);
    };
    callbacks.portal_stopped = [&net] {
        ESP_LOGI(TAG, "Setup network closed");
        esp_timer_stop(net.portal_timer);
        if (net.options.on_portal_stopped) {
            net.options.on_portal_stopped();
        }
    };
    callbacks.connected = [&net](const std::string& ssid, const std::string& ip) {
        on_connected(net, ssid, ip);
    };
    callbacks.disconnected = [] { ESP_LOGW(TAG, "Disconnected"); };
    callbacks.connect_failed = [](const std::string& ssid) {
        ESP_LOGW(TAG, "Could not connect to \"%s\"", ssid.c_str());
        improv_serial_connect_failed(ssid);
    };
    if ((err = net.wifi.begin(std::move(options), std::move(callbacks))) != ESP_OK) {
        return err;
    }
    // Modem sleep saves power but delays every request by up to a few hundred milliseconds.
    ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK_WITHOUT_ABORT(wifi_scan_init());  // only Improv's scan needs it
    return ESP_OK;
}

}  // namespace

esp_err_t net_start(NetOptions options) {
    if (instance.load()) {
        return ESP_ERR_INVALID_STATE;
    }
    Net* net = new Net;
    net->options = std::move(options);
    esp_err_t err = start_wifi(*net);
    net->wifi_ok = err == ESP_OK;
    instance = net;

    if (esp_err_t improv =
            improv_serial_start(net->options.device_name, net->wifi_ok ? &net->wifi : nullptr);
        improv != ESP_OK) {
        ESP_LOGE(TAG, "Improv unavailable: %s", esp_err_to_name(improv));
    }
    if (err == ESP_OK) {
        err = net->wifi.start();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi unavailable: %s", esp_err_to_name(err));
    }
    return ESP_OK;
}

NetStatus net_status() {
    const Net* net = instance;
    if (!net) {
        return {};
    }
    NetStatus status;
    status.hostname = net->options.hostname;
    if (net->wifi_ok) {
        status.connected = net->wifi.state() == flexifi::WifiState::Connected;
        status.portal_active = net->wifi.portal_active();
        status.ssid = net->wifi.ssid();
        status.ip = net->wifi.ip();
    }
    return status;
}

}  // namespace lumicore
