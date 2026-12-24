#include "wifi_scan.hpp"

#include <atomic>

#include "esp_event.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

// The Wi-Fi driver accepts a scan while another is running, silently aborts the first, and gives
// its caller an empty or partial list. Flexifi's portal scans too and does not say when, so every
// esp_wifi_scan_start() in the firmware goes through a gate (--wrap in CMakeLists.txt).
extern "C" esp_err_t __real_esp_wifi_scan_start(const wifi_scan_config_t* config, bool block);

namespace lumicore {

namespace {

enum class Owner : uint8_t { None, Other, Us };

constexpr uint16_t kMaxResults = 40;
constexpr int64_t kMaxScanUs = 15'000'000;

std::atomic<Owner> owner = Owner::None;
std::atomic<int64_t> started_at = 0;
SemaphoreHandle_t finished = nullptr;
bool completed = false;
std::vector<wifi_ap_record_t> records;

esp_err_t start_scan(Owner who, const wifi_scan_config_t* config, bool block) {
    // A scan always ends with an event. The age check only prevents a lockout if one is lost.
    if (owner != Owner::None && esp_timer_get_time() - started_at > kMaxScanUs) {
        owner = Owner::None;
    }
    Owner none = Owner::None;
    if (!owner.compare_exchange_strong(none, who)) {
        return ESP_ERR_WIFI_STATE;
    }
    started_at = esp_timer_get_time();
    const esp_err_t err = __real_esp_wifi_scan_start(config, block);
    if (err != ESP_OK) {
        owner = Owner::None;
    }
    return err;
}

// Copies the records on the event task, before Flexifi's task clears the driver's list.
void on_scan_done(void*, esp_event_base_t, int32_t, void* event) {
    if (owner.exchange(Owner::None) != Owner::Us) {
        return;
    }
    uint16_t count = kMaxResults;
    records.resize(count);
    completed = static_cast<wifi_event_sta_scan_done_t*>(event)->status == 0 &&
                esp_wifi_scan_get_ap_records(&count, records.data()) == ESP_OK;
    records.resize(completed ? count : 0);
    xSemaphoreGive(finished);
}

}  // namespace

esp_err_t wifi_scan_init() {
    finished = xSemaphoreCreateBinary();
    if (!finished) {
        return ESP_ERR_NO_MEM;
    }
    return esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, on_scan_done, nullptr);
}

esp_err_t wifi_scan(std::vector<wifi_ap_record_t>& results) {
    if (!finished) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err;
    for (int i = 0; (err = start_scan(Owner::Us, nullptr, false)) == ESP_ERR_WIFI_STATE; ++i) {
        if (i == 50) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    if (err != ESP_OK) {
        return err;
    }
    if (!xSemaphoreTake(finished, pdMS_TO_TICKS(kMaxScanUs / 1000))) {
        Owner us = Owner::Us;
        if (owner.compare_exchange_strong(us, Owner::None)) {
            return ESP_ERR_TIMEOUT;
        }
        xSemaphoreTake(finished, portMAX_DELAY);  // it finished just now
    }
    results = std::move(records);
    records = {};
    return completed ? ESP_OK : ESP_FAIL;
}

}  // namespace lumicore

extern "C" esp_err_t __wrap_esp_wifi_scan_start(const wifi_scan_config_t* config, bool block) {
    return lumicore::start_scan(lumicore::Owner::Other, config, block);
}
