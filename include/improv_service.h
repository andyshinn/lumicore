#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <improv.h>
#include <functional>

class LumicoreImprovService {
   public:
    LumicoreImprovService();
    ~LumicoreImprovService();

    // Core lifecycle
    bool begin();
    void process();
    void stop();

    // Status
    bool isProvisioning() const;
    bool isEnabled() const;

    // Configuration
    void setDeviceInfo(const String& name, const String& version, const String& chipFamily);
    void setIdentifyCallback(std::function<void()> callback);
    void setProvisioningCallback(std::function<void(const String&, const String&)> callback);
    void setErrorCallback(std::function<void(improv::Error)> callback);

    // State management
    void setState(improv::State state);
    void setError(improv::Error error);

   private:
    bool enabled;
    bool provisioning;
    improv::State currentState;
    
    // Device information
    String deviceName;
    String deviceVersion;
    String chipFamily;
    
    // Callbacks
    std::function<void()> identifyCallback;
    std::function<void(const String&, const String&)> provisioningCallback;
    std::function<void(improv::Error)> errorCallback;
    
    // Serial communication
    void processSerial();
    void handleCommand(improv::Command cmd);
    void sendResponse(const std::vector<uint8_t>& data);
    
    // Command handlers
    void handleWifiSettings(const std::vector<uint8_t>& data);
    void handleIdentify();
    void handleGetDeviceInfo();
    
    // State callbacks
    void onCommandCallback(improv::Command cmd);
    void onErrorCallback(improv::Error error);
    
    // Helper methods
    std::vector<uint8_t> buildDeviceInfoResponse();
    std::vector<uint8_t> buildString(const String& str);
    void logState(improv::State state);
    void logError(improv::Error error);
};