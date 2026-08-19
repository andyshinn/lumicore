#include "improv_service.h"
#include "config.h"
#include "esp32-hal-log.h"

static const char* TAG = "IMPROV_SERVICE";

LumicoreImprovService::LumicoreImprovService()
    : enabled(false),
      provisioning(false),
      currentState(improv::STATE_STOPPED),
      deviceName("Lumicore"),
      deviceVersion("1.0.0"),
      chipFamily("ESP32") {
}

LumicoreImprovService::~LumicoreImprovService() {
    stop();
}

bool LumicoreImprovService::begin() {
    ESP_LOGI(TAG, "Starting Improv WiFi provisioning service");
    
    // Initialize serial communication
    Serial.begin(115200);
    while (!Serial) {
        delay(10);
    }
    
    // Set initial state
    setState(improv::STATE_AWAITING_AUTHORIZATION);
    
    enabled = true;
    ESP_LOGI(TAG, "Improv service started");
    ESP_LOGI(TAG, "Device: %s v%s (%s)", deviceName.c_str(), deviceVersion.c_str(), chipFamily.c_str());
    
    return true;
}

void LumicoreImprovService::process() {
    if (!enabled) return;
    
    // Process serial commands
    processSerial();
}

void LumicoreImprovService::stop() {
    if (!enabled) return;
    
    ESP_LOGI(TAG, "Stopping Improv service");
    
    setState(improv::STATE_STOPPED);
    enabled = false;
    provisioning = false;
    
    ESP_LOGI(TAG, "Improv service stopped");
}

bool LumicoreImprovService::isProvisioning() const {
    return provisioning;
}

bool LumicoreImprovService::isEnabled() const {
    return enabled;
}

void LumicoreImprovService::setDeviceInfo(const String& name, const String& version, const String& chipFamily) {
    deviceName = name;
    deviceVersion = version;
    this->chipFamily = chipFamily;
    
    ESP_LOGI(TAG, "Device info updated: %s v%s (%s)", name.c_str(), version.c_str(), chipFamily.c_str());
}

void LumicoreImprovService::setIdentifyCallback(std::function<void()> callback) {
    identifyCallback = callback;
}

void LumicoreImprovService::setProvisioningCallback(std::function<void(const String&, const String&)> callback) {
    provisioningCallback = callback;
}

void LumicoreImprovService::setErrorCallback(std::function<void(improv::Error)> callback) {
    errorCallback = callback;
}

void LumicoreImprovService::setState(improv::State state) {
    if (currentState != state) {
        currentState = state;
        logState(state);
        
        // Update provisioning flag
        provisioning = (state == improv::STATE_AWAITING_AUTHORIZATION);
    }
}

void LumicoreImprovService::setError(improv::Error error) {
    logError(error);
    
    if (errorCallback) {
        errorCallback(error);
    }
}

void LumicoreImprovService::processSerial() {
    static uint8_t buffer[128];
    static size_t position = 0;
    
    while (Serial.available()) {
        uint8_t byte = Serial.read();
        
        if (position >= sizeof(buffer)) {
            position = 0; // Reset buffer on overflow
        }
        
        buffer[position] = byte;
        position++;
        
        // Try to parse when we have enough data
        if (position >= 6) { // Minimum header size
            auto result = improv::parse_improv_serial_byte(
                position,
                byte,
                buffer,
                [this](improv::ImprovCommand cmd) -> bool {
                    this->onCommandCallback(cmd.command);
                    return true;
                },
                [this](improv::Error error) {
                    this->onErrorCallback(error);
                }
            );
            
            if (result) {
                position = 0; // Reset after successful parse
            }
        }
    }
}

void LumicoreImprovService::handleCommand(improv::Command cmd) {
    switch (cmd) {
        case improv::WIFI_SETTINGS:
            handleWifiSettings({});
            break;
        case improv::IDENTIFY:
            handleIdentify();
            break;
        case improv::GET_DEVICE_INFO:
            handleGetDeviceInfo();
            break;
        default:
            ESP_LOGW(TAG, "Unknown command: %d", cmd);
            setError(improv::ERROR_UNKNOWN_RPC);
            break;
    }
}

void LumicoreImprovService::sendResponse(const std::vector<uint8_t>& data) {
    Serial.write(data.data(), data.size());
    Serial.flush();
}

void LumicoreImprovService::handleWifiSettings(const std::vector<uint8_t>& data) {
    ESP_LOGI(TAG, "Processing WiFi settings command");
    
    // TODO: Implement proper WiFi settings parsing
    // For now, use placeholder credentials for testing
    String ssid = "TestNetwork";
    String password = "TestPassword";
    
    ESP_LOGI(TAG, "Received WiFi credentials - SSID: %s", ssid.c_str());
    
    // Call provisioning callback
    if (provisioningCallback) {
        provisioningCallback(ssid, password);
    }
}

void LumicoreImprovService::handleIdentify() {
    ESP_LOGI(TAG, "Processing identify command");
    
    // Call identify callback (could blink LED, etc.)
    if (identifyCallback) {
        identifyCallback();
    }
    
    // Send response
    std::vector<String> emptyData;
    auto response = improv::build_rpc_response(improv::IDENTIFY, emptyData);
    sendResponse(response);
}

void LumicoreImprovService::handleGetDeviceInfo() {
    ESP_LOGI(TAG, "Processing get device info command");
    
    // Build device info response
    std::vector<String> deviceInfo;
    deviceInfo.push_back(deviceName);
    deviceInfo.push_back(deviceVersion);
    deviceInfo.push_back(chipFamily);
    
    auto response = improv::build_rpc_response(improv::GET_DEVICE_INFO, deviceInfo);
    sendResponse(response);
}

void LumicoreImprovService::onCommandCallback(improv::Command cmd) {
    ESP_LOGI(TAG, "Received command: %d", cmd);
    handleCommand(cmd);
}

void LumicoreImprovService::onErrorCallback(improv::Error error) {
    setError(error);
}

std::vector<uint8_t> LumicoreImprovService::buildDeviceInfoResponse() {
    // This method is no longer needed as we use the API directly
    return {};
}

std::vector<uint8_t> LumicoreImprovService::buildString(const String& str) {
    // This method is no longer needed as we use the API directly
    return {};
}

void LumicoreImprovService::logState(improv::State state) {
    const char* stateStr = "Unknown";
    switch (state) {
        case improv::STATE_STOPPED:
            stateStr = "Stopped";
            break;
        case improv::STATE_AWAITING_AUTHORIZATION:
            stateStr = "Awaiting Authorization";
            break;
        case improv::STATE_PROVISIONED:
            stateStr = "Provisioned";
            break;
    }
    ESP_LOGI(TAG, "State changed to: %s", stateStr);
}

void LumicoreImprovService::logError(improv::Error error) {
    const char* errorStr = "Unknown";
    switch (error) {
        case improv::ERROR_NONE:
            errorStr = "None";
            break;
        case improv::ERROR_INVALID_RPC:
            errorStr = "Invalid RPC";
            break;
        case improv::ERROR_UNKNOWN_RPC:
            errorStr = "Unknown RPC";
            break;
        case improv::ERROR_UNABLE_TO_CONNECT:
            errorStr = "Unable to Connect";
            break;
        case improv::ERROR_NOT_AUTHORIZED:
            errorStr = "Not Authorized";
            break;
    }
    ESP_LOGE(TAG, "Error: %s", errorStr);
}