#include "improv_serial.hpp"

#include <cstdio>
#include <mutex>
#include <vector>

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "improv.hpp"
#include "lc_core/types.hpp"
#include "printable.hpp"

namespace lumicore {

using namespace improv;

namespace {

constexpr char TAG[] = "improv";
constexpr uart_port_t kPort = UART_NUM_0;
// Only a fallback: Flexifi reports the result of a connection attempt sooner.
constexpr int64_t kProvisionTimeoutUs = 45'000'000;
constexpr int64_t kScanRetryUs = 5'000'000;

std::string device_name;
flexifi::Flexifi* wifi = nullptr;
SemaphoreHandle_t scan_done = nullptr;

std::mutex mutex;
std::string pending_ssid;  // network Improv is connecting to; empty if none
int pending_attempts = 0;  // each one gets its own result, and only the last one counts
int64_t pending_since = 0;

// Log output holds the stdout lock for a whole line, so a frame is never split by one.
void send(const std::string& frame) {
    flockfile(stdout);
    fflush(stdout);
    uart_write_bytes(kPort, frame.data(), frame.size());
    funlockfile(stdout);
}

void add_pending(const std::string& ssid) {
    std::lock_guard lock(mutex);
    pending_attempts = ssid == pending_ssid ? pending_attempts + 1 : 1;
    pending_ssid = ssid;
    pending_since = esp_timer_get_time();
}

// True if this settles the request, which the caller then reports.
// Flexifi's results only carry the SSID, so if the portal was already trying the same network, its
// interrupted attempt is reported here as a failure. The client then has to try again.
bool take_pending(const std::string& ssid, bool connected) {
    std::lock_guard lock(mutex);
    if (pending_ssid.empty() || pending_ssid != ssid || (!connected && --pending_attempts > 0)) {
        return false;
    }
    pending_ssid.clear();
    return true;
}

std::string expired_ssid() {
    std::lock_guard lock(mutex);
    return esp_timer_get_time() - pending_since > kProvisionTimeoutUs ? pending_ssid : "";
}

State current_state() {
    if (!wifi) {
        return State::Stopped;
    }
    {
        std::lock_guard lock(mutex);
        if (!pending_ssid.empty()) {
            return State::Provisioning;
        }
    }
    return wifi->state() == flexifi::WifiState::Connected ? State::Provisioned : State::Ready;
}

void send_url(Command command) {
    send(build_result(command, {"http://" + wifi->ip() + "/api/v1/info"}));
}

void send_connect_failed() {
    send(build_error(Error::UnableToConnect));
    send(build_state(current_state()));
}

esp_err_t find_networks(std::vector<flexifi::ScanNetwork>& found) {
    if (!wifi) {
        return ESP_ERR_INVALID_STATE;
    }
    const int64_t give_up_at = esp_timer_get_time() + kScanRetryUs;
    while (true) {
        esp_err_t result = ESP_FAIL;
        // The references stay valid, because this waits for the callback, which always runs.
        const esp_err_t err = wifi->scan([&](esp_err_t e, const auto& networks) {
            result = e;
            found = networks;
            xSemaphoreGive(scan_done);
        });
        if (err != ESP_OK) {
            return err;
        }
        xSemaphoreTake(scan_done, portMAX_DELAY);
        // A connection attempt is in progress.
        if (result != ESP_ERR_WIFI_STATE || esp_timer_get_time() > give_up_at) {
            return result;
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

void scan() {
    std::vector<flexifi::ScanNetwork> found;
    if (esp_err_t err = find_networks(found); err != ESP_OK) {
        ESP_LOGW(TAG, "Scan failed: %s", esp_err_to_name(err));
        send(build_error(Error::Unknown));
        return;
    }
    for (const auto& network : found) {
        send(build_result(
            Command::Scan,
            {network.ssid, std::to_string(network.rssi), network.secured ? "YES" : "NO"}));
    }
    send(build_result(Command::Scan, {}));
}

void connect(const Rpc& rpc) {
    if (!wifi) {
        send_connect_failed();
        return;
    }
    ESP_LOGI(TAG, "Connecting to \"%s\"", printable(rpc.ssid).c_str());
    add_pending(rpc.ssid);
    send(build_state(State::Provisioning));
    if (esp_err_t err = wifi->connect(rpc.ssid, rpc.password); err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot connect: %s", esp_err_to_name(err));
        improv_serial_connect_failed(rpc.ssid);
    }
}

void handle_rpc(std::span<const uint8_t> data) {
    const auto rpc = parse_rpc(data);
    if (!rpc) {
        send(build_error(Error::InvalidRpc));
        return;
    }
    switch (rpc->command) {
        case Command::WifiSettings:
            send(build_error(Error::None));
            connect(*rpc);
            break;
        case Command::CurrentState: {
            send(build_error(Error::None));
            const State state = current_state();
            send(build_state(state));
            if (state == State::Provisioned) {
                send_url(Command::CurrentState);
            }
            break;
        }
        case Command::DeviceInfo:
            send(build_error(Error::None));
            send(build_result(Command::DeviceInfo,
                              {"Lumicore", kVersion, CONFIG_IDF_TARGET, device_name}));
            break;
        case Command::Scan:
            send(build_error(Error::None));
            scan();
            break;
        default:
            send(build_error(Error::UnknownRpc));
    }
}

void task(void*) {
    Parser parser;
    uint8_t byte;
    while (true) {
        // Checked on every pass, so a client that keeps sending cannot hold it off.
        if (const std::string ssid = expired_ssid(); !ssid.empty()) {
            improv_serial_connect_failed(ssid);
        }
        if (uart_read_bytes(kPort, &byte, 1, pdMS_TO_TICKS(1000)) != 1) {
            parser.reset();
            continue;
        }
        const Parser::Result result = parser.push(byte);
        if (result == Parser::Result::Incomplete) {
            continue;
        }
        if (result == Parser::Result::BadChecksum) {
            send(build_error(Error::InvalidRpc));
        } else if (parser.type() == Type::Rpc) {
            handle_rpc(parser.data());
        }
        parser.reset();  // it may hold a password
    }
}

}  // namespace

esp_err_t improv_serial_start(std::string name, flexifi::Flexifi* flexifi) {
    device_name = std::move(name);
    wifi = flexifi;
    // Receive only needs the driver; the console keeps writing without it.
    if (esp_err_t err = uart_driver_install(kPort, 512, 0, 0, nullptr, 0); err != ESP_OK) {
        return err;
    }
    scan_done = xSemaphoreCreateBinary();
    if (!scan_done ||
        xTaskCreatePinnedToCore(task, "improv", 4096, nullptr, 3, nullptr, 0) != pdPASS) {
        uart_driver_delete(kPort);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void improv_serial_connected(const std::string& ssid) {
    if (take_pending(ssid, true)) {
        send(build_state(State::Provisioned));
        send_url(Command::WifiSettings);
    }
}

void improv_serial_connect_failed(const std::string& ssid) {
    if (take_pending(ssid, false)) {
        send_connect_failed();
    }
}

}  // namespace lumicore
