#include "lc_storage/config_store.hpp"

#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "config_codec.hpp"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

namespace lumicore {
namespace {

constexpr char TAG[] = "storage";
constexpr TickType_t kIdleBeforeWrite = pdMS_TO_TICKS(3000);
constexpr TickType_t kRetryDelay = pdMS_TO_TICKS(5000);
constexpr size_t kMaxFileSize = 4096;

template <typename T>
struct Saved {
    const char* path;
    const char* temp_path;
    T value{};
    T on_flash{};
    bool on_flash_valid = false;  // false if the file is missing or needed repair
    bool dirty = false;

    void set(const T& next) {
        value = next;
        dirty = !on_flash_valid || value != on_flash;
    }
};

// Never held during a flash write.
std::mutex values_mutex;
Saved<DeviceConfig> saved_config{"/fs/config.json", "/fs/config.tmp"};
Saved<LightState> saved_state{"/fs/state.json", "/fs/state.tmp"};
std::function<bool()> gate_acquire;
std::function<void()> gate_release;

std::mutex write_mutex;  // one writer at a time; taken before values_mutex
bool mounted = false;
TaskHandle_t flusher = nullptr;

bool read_file(const char* path, std::string& out) {
    FILE* file = fopen(path, "r");
    if (!file) {
        return false;
    }
    out.resize(kMaxFileSize);
    out.resize(fread(out.data(), 1, out.size(), file));
    fclose(file);
    return true;
}

// The rename is atomic in LittleFS, so power loss leaves the old file or the new one.
esp_err_t replace_file(const char* path, const char* temp_path, const std::string& text) {
    FILE* file = fopen(temp_path, "w");
    bool ok = file && fwrite(text.data(), 1, text.size(), file) == text.size() &&
              fflush(file) == 0 && fsync(fileno(file)) == 0;
    if (file) {
        ok = fclose(file) == 0 && ok;
    }
    if (!ok || rename(temp_path, path) != 0) {
        ESP_LOGE(TAG, "Writing %s failed: %s", path, strerror(errno));
        return ESP_FAIL;
    }
    return ESP_OK;
}

template <typename T>
void load(Saved<T>& saved) {
    std::string text;
    if (!read_file(saved.path, text)) {
        ESP_LOGI(TAG, "No %s, using defaults", saved.path);
        return;
    }
    saved.on_flash_valid = parse(text, saved.value);
    saved.on_flash = saved.value;
    if (saved.on_flash_valid) {
        ESP_LOGI(TAG, "Loaded %s", saved.path);
    } else {
        ESP_LOGW(TAG, "%s has missing or bad values, using defaults for them", saved.path);
    }
}

template <typename T>
esp_err_t save(Saved<T>& saved) {
    T value;
    std::function<bool()> acquire;
    std::function<void()> release;
    {
        std::lock_guard lock(values_mutex);
        if (!saved.dirty) {
            return ESP_OK;
        }
        value = saved.value;
        acquire = gate_acquire;
        release = gate_release;
    }

    const std::string text = to_json(value);
    if (text.empty()) {
        return ESP_ERR_NO_MEM;
    }
    if (acquire && !acquire()) {
        ESP_LOGW(TAG, "Output did not pause, %s not written yet", saved.path);
        return ESP_ERR_TIMEOUT;
    }
    const esp_err_t err = replace_file(saved.path, saved.temp_path, text);
    if (release) {
        release();
    }
    if (err != ESP_OK) {
        return err;
    }

    std::lock_guard lock(values_mutex);
    saved.on_flash = value;
    saved.on_flash_valid = true;
    saved.dirty = saved.value != value;
    ESP_LOGI(TAG, "Saved %s", saved.path);
    return ESP_OK;
}

esp_err_t save_all() {
    std::lock_guard lock(write_mutex);
    if (!mounted) {
        return ESP_ERR_INVALID_STATE;
    }
    const esp_err_t config_err = save(saved_config);
    const esp_err_t state_err = save(saved_state);
    return config_err != ESP_OK ? config_err : state_err;
}

void flusher_task(void*) {
    TickType_t wait = portMAX_DELAY;
    for (;;) {
        if (ulTaskNotifyTake(pdTRUE, wait)) {
            wait = kIdleBeforeWrite;  // restarts with every change
        } else {
            wait = save_all() == ESP_OK ? portMAX_DELAY : kRetryDelay;
        }
    }
}

template <typename T>
void set(Saved<T>& saved, const T& value) {
    bool dirty;
    {
        std::lock_guard lock(values_mutex);
        saved.set(value);
        dirty = saved.dirty;
    }
    if (dirty && flusher) {
        xTaskNotifyGive(flusher);
    }
}

void warn_about_strapping_pins(const DeviceConfig& config) {
    for (int pin : {config.data_pin, config.clock_pin}) {
        if (pin_use(pin) == PinUse::Strapping) {
            ESP_LOGW(TAG, "GPIO%d is a strapping pin: LED hardware on it can block booting", pin);
        }
    }
}

esp_err_t init_nvs() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "Erasing NVS: %s", esp_err_to_name(err));
        err = nvs_flash_erase();
        if (err == ESP_OK) {
            err = nvs_flash_init();
        }
    }
    return err;
}

}  // namespace

esp_err_t ConfigStore::begin() {
    if (esp_err_t err = init_nvs(); err != ESP_OK) {
        return err;
    }

    esp_vfs_littlefs_conf_t fs = {};
    fs.base_path = "/fs";
    fs.partition_label = "storage";
    fs.format_if_mount_failed = true;
    if (esp_err_t err = esp_vfs_littlefs_register(&fs); err != ESP_OK) {
        ESP_LOGE(TAG, "No file system, changes will not be saved: %s", esp_err_to_name(err));
    } else {
        mounted = true;
        load(saved_config);
        load(saved_state);
        if (xTaskCreatePinnedToCore(flusher_task, "storage", 4096, nullptr, 1, &flusher, 0) !=
            pdPASS) {
            return ESP_ERR_NO_MEM;
        }
    }
    warn_about_strapping_pins(config());
    return ESP_OK;
}

DeviceConfig ConfigStore::config() const {
    std::lock_guard lock(values_mutex);
    return saved_config.value;
}

LightState ConfigStore::state() const {
    std::lock_guard lock(values_mutex);
    return saved_state.value;
}

esp_err_t ConfigStore::set_config(const DeviceConfig& config) {
    if (const char* key = config_error(config)) {
        ESP_LOGW(TAG, "Config rejected: bad %s", key);
        return ESP_ERR_INVALID_ARG;
    }
    warn_about_strapping_pins(config);
    set(saved_config, config);
    return ESP_OK;
}

void ConfigStore::set_state(const LightState& state) {
    set(saved_state, clamped(state));
}

void ConfigStore::set_flash_gate(std::function<bool()> acquire, std::function<void()> release) {
    std::lock_guard lock(values_mutex);
    gate_acquire = std::move(acquire);
    gate_release = std::move(release);
}

esp_err_t ConfigStore::flush() {
    return save_all();
}

}  // namespace lumicore
