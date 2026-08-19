#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <ESPAsyncWebServer.h>

// Forward declarations
class LumicoreWiFiManager;
class LumicoreMDNSService;
class LumicoreLEDController;

class LumicoreHTTPServer {
   public:
    LumicoreHTTPServer(uint16_t port = 80);
    ~LumicoreHTTPServer();

    bool begin();
    void process();

    // Component registration
    void setWiFiManager(LumicoreWiFiManager* wifiMgr);
    void setMDNSService(LumicoreMDNSService* mdnsService);
    void setLEDController(LumicoreLEDController* ledController);

    // Server control
    void stop();
    bool isRunning() const;

   private:
    AsyncWebServer* server;
    uint16_t port;
    bool running;

    // Component references
    LumicoreWiFiManager* wifiManager;
    LumicoreMDNSService* mdnsService;
    LumicoreLEDController* ledController;

    // Route handlers
    void setupRoutes();
    void handleRoot(AsyncWebServerRequest* request);
    void handleConfig(AsyncWebServerRequest* request);
    void handleLEDControl(AsyncWebServerRequest* request);
    void handleNotFound(AsyncWebServerRequest* request);

    // Utility methods
    String getDeviceInfo() const;
    bool validateLEDRequest(AsyncWebServerRequest* request, int& brightness, bool& rainbow);
    void logRequest(AsyncWebServerRequest* request, const String& handler) const;
};