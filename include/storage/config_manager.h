#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "config.h"
#include "filesystem_manager.h"

class LumicoreConfigManager {
   public:
    LumicoreConfigManager(LumicoreFileSystem* fs);
    ~LumicoreConfigManager();

    bool begin();

    // Device configuration
    bool loadDeviceConfig();
    bool saveDeviceConfig();
    String getDeviceName();
    void setDeviceName(const String& name);
    String getHostname();
    void setHostname(const String& hostname);
    int getLEDCount();
    void setLEDCount(int count);
    int getLEDPin();
    void setLEDPin(int pin);
    uint8_t getBrightness();
    void setBrightness(uint8_t brightness);

    // Current effect state
    bool loadCurrentEffectState();
    bool saveCurrentEffectState();
    String getCurrentEffect();
    void setCurrentEffect(const String& effect);
    String getCurrentPalette();
    void setCurrentPalette(const String& palette);
    JsonObject getCurrentEffectParameters();
    void setCurrentEffectParameters(const JsonObject& params);

    // Configuration file paths
    static const char* DEVICE_CONFIG_PATH;
    static const char* CURRENT_STATE_PATH;

   private:
    LumicoreFileSystem* fileSystem;
    JsonDocument deviceConfig;
    JsonDocument currentState;
    bool deviceConfigLoaded;
    bool currentStateLoaded;

    void setDefaultDeviceConfig();
    void setDefaultCurrentState();

    static const char* TAG;
};