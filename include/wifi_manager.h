#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <Flexifi.h>
#include "improv_service.h"

class LumicoreWiFiManager {
   public:
    LumicoreWiFiManager();
    ~LumicoreWiFiManager();

    bool begin();
    void process();

    bool isConnected() const;
    String getIP() const;
    String getSSID() const;

    // Configuration
    void setAPCredentials(const String& apName, const String& apPassword);
    void setConfigPortalTimeout(int timeout);

    // Status
    bool getConnectionStatus(String& ip, String& ssid) const;

    // Get the web server instance for sharing with HTTP server
    AsyncWebServer* getWebServer();

    // Check if portal is active
    bool isPortalActive() const;

    // Improv provisioning
    void enableImprov(bool enable = true);
    bool isImprovEnabled() const;
    void setImprovDeviceInfo(const String& name, const String& version, const String& chipFamily);

   private:
    AsyncWebServer* webServer;
    Flexifi* portal;
    LumicoreImprovService* improvService;
    
    String apName;
    String apPassword;
    int configTimeout;

    bool connectionState;
    String currentIP;
    String currentSSID;
    
    // Track last connection state
    bool lastConnectionState;
    
    // Update connection info
    void updateConnectionInfo();
    
    // FlexiFi callbacks
    void setupCallbacks();
    
    // Improv callbacks
    void setupImprovCallbacks();
    void handleImprovProvisioning(const String& ssid, const String& password);
};