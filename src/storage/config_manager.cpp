#include "storage/config_manager.h"

static const char* TAG = "CONFIG_MANAGER";

const char* LumicoreConfigManager::TAG = "CONFIG_MANAGER";
const char* LumicoreConfigManager::DEVICE_CONFIG_PATH = CONFIG_DEVICE_PATH;
const char* LumicoreConfigManager::CURRENT_STATE_PATH = CONFIG_STATE_PATH;

LumicoreConfigManager::LumicoreConfigManager(LumicoreFileSystem* fs)
    : fileSystem(fs),
      deviceConfigLoaded(false),
      currentStateLoaded(false) {}

LumicoreConfigManager::~LumicoreConfigManager() {}

bool LumicoreConfigManager::begin() {
    if (!fileSystem) {
        ESP_LOGE(TAG, "FileSystem not provided");
        return false;
    }

    ESP_LOGI(TAG, "Initializing configuration manager...");

    // Load device configuration
    if (!loadDeviceConfig()) {
        ESP_LOGW(TAG, "Failed to load device config, using defaults");
        setDefaultDeviceConfig();
        saveDeviceConfig();
    }

    // Load current effect state
    if (!loadCurrentEffectState()) {
        ESP_LOGW(TAG, "Failed to load current state, using defaults");
        setDefaultCurrentState();
        saveCurrentEffectState();
    }

    ESP_LOGI(TAG, "Configuration manager initialized");
    return true;
}

bool LumicoreConfigManager::loadDeviceConfig() {
    if (!fileSystem->exists(DEVICE_CONFIG_PATH)) {
        ESP_LOGD(TAG, "Device config file does not exist");
        return false;
    }

    String content = fileSystem->readFile(DEVICE_CONFIG_PATH);
    if (content.isEmpty()) {
        ESP_LOGW(TAG, "Device config file is empty");
        return false;
    }

    DeserializationError error = deserializeJson(deviceConfig, content);
    if (error) {
        ESP_LOGE(TAG, "Failed to parse device config: %s", error.c_str());
        return false;
    }

    deviceConfigLoaded = true;
    ESP_LOGI(TAG, "Device config loaded successfully");
    return true;
}

bool LumicoreConfigManager::saveDeviceConfig() {
    String content;
    serializeJsonPretty(deviceConfig, content);

    if (fileSystem->writeFile(DEVICE_CONFIG_PATH, content)) {
        ESP_LOGI(TAG, "Device config saved successfully");
        return true;
    } else {
        ESP_LOGE(TAG, "Failed to save device config");
        return false;
    }
}

bool LumicoreConfigManager::loadCurrentEffectState() {
    if (!fileSystem->exists(CURRENT_STATE_PATH)) {
        ESP_LOGD(TAG, "Current state file does not exist");
        return false;
    }

    String content = fileSystem->readFile(CURRENT_STATE_PATH);
    if (content.isEmpty()) {
        ESP_LOGW(TAG, "Current state file is empty");
        return false;
    }

    DeserializationError error = deserializeJson(currentState, content);
    if (error) {
        ESP_LOGE(TAG, "Failed to parse current state: %s", error.c_str());
        return false;
    }

    currentStateLoaded = true;
    ESP_LOGI(TAG, "Current state loaded successfully");
    return true;
}

bool LumicoreConfigManager::saveCurrentEffectState() {
    String content;
    serializeJsonPretty(currentState, content);

    if (fileSystem->writeFile(CURRENT_STATE_PATH, content)) {
        ESP_LOGD(TAG, "Current state saved successfully");
        return true;
    } else {
        ESP_LOGE(TAG, "Failed to save current state");
        return false;
    }
}

String LumicoreConfigManager::getDeviceName() {
    return deviceConfig["device_name"] | "Lumicore Device";
}

void LumicoreConfigManager::setDeviceName(const String& name) {
    deviceConfig["device_name"] = name;
}

String LumicoreConfigManager::getHostname() {
    return deviceConfig["hostname"] | "lumicore";
}

void LumicoreConfigManager::setHostname(const String& hostname) {
    deviceConfig["hostname"] = hostname;
}

int LumicoreConfigManager::getLEDCount() {
    return deviceConfig["led_count"] | 100;
}

void LumicoreConfigManager::setLEDCount(int count) {
    deviceConfig["led_count"] = count;
}

int LumicoreConfigManager::getLEDPin() {
    return deviceConfig["led_pin"] | 2;
}

void LumicoreConfigManager::setLEDPin(int pin) {
    deviceConfig["led_pin"] = pin;
}

uint8_t LumicoreConfigManager::getBrightness() {
    return deviceConfig["brightness"] | 128;
}

void LumicoreConfigManager::setBrightness(uint8_t brightness) {
    deviceConfig["brightness"] = brightness;
}

String LumicoreConfigManager::getCurrentEffect() {
    return currentState["effect"] | "rainbow";
}

void LumicoreConfigManager::setCurrentEffect(const String& effect) {
    currentState["effect"] = effect;
}

String LumicoreConfigManager::getCurrentPalette() {
    return currentState["palette"] | "rainbow";
}

void LumicoreConfigManager::setCurrentPalette(const String& palette) {
    currentState["palette"] = palette;
}

JsonObject LumicoreConfigManager::getCurrentEffectParameters() {
    return currentState["parameters"].as<JsonObject>();
}

void LumicoreConfigManager::setCurrentEffectParameters(const JsonObject& params) {
    currentState["parameters"] = params;
}

void LumicoreConfigManager::setDefaultDeviceConfig() {
    deviceConfig.clear();
    deviceConfig["device_name"] = String(DEVICE_NAME) + " Device";
    deviceConfig["hostname"] = DEVICE_NAME;
    deviceConfig["led_count"] = DEFAULT_NUM_LEDS;
    deviceConfig["led_pin"] = DEFAULT_LED_PIN;
    deviceConfig["brightness"] = DEFAULT_BRIGHTNESS;
    deviceConfig["version"] = DEVICE_VERSION;
}

void LumicoreConfigManager::setDefaultCurrentState() {
    currentState.clear();
    currentState["effect"] = "rainbow";
    currentState["palette"] = "rainbow";
    currentState["parameters"]["speed"] = 128;
    currentState["parameters"]["brightness"] = 255;
}