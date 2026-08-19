#include "http_server.h"

#include "esp32-hal-log.h"
#include "led_controller.h"
#include "mdns_service.h"
#include "wifi_manager.h"

static const char* TAG = "HTTP_SERVER";

LumicoreHTTPServer::LumicoreHTTPServer(uint16_t port)
    : server(nullptr),
      port(port),
      running(false),
      wifiManager(nullptr),
      mdnsService(nullptr),
      ledController(nullptr) {}

LumicoreHTTPServer::~LumicoreHTTPServer() {
    stop();
}

bool LumicoreHTTPServer::begin() {
    ESP_LOGI(TAG, "Setting up HTTP server routes...");

    if (!wifiManager) {
        ESP_LOGE(TAG, "Error: WiFiManager not set");
        return false;
    }

    server = wifiManager->getWebServer();
    if (!server) {
        ESP_LOGE(TAG, "Error: Could not get web server from WiFiManager");
        return false;
    }

    setupRoutes();
    // Note: server is already started by FlexiFi

    running = true;
    ESP_LOGI(TAG, "HTTP server routes configured on port %d", port);

    return true;
}

void LumicoreHTTPServer::process() {
    // AsyncWebServer handles requests automatically
    // This method is here for future extensions if needed
}

void LumicoreHTTPServer::setWiFiManager(LumicoreWiFiManager* wifiMgr) {
    this->wifiManager = wifiMgr;
}

void LumicoreHTTPServer::setMDNSService(LumicoreMDNSService* mdnsService) {
    this->mdnsService = mdnsService;
}

void LumicoreHTTPServer::setLEDController(LumicoreLEDController* ledController) {
    this->ledController = ledController;
}

void LumicoreHTTPServer::stop() {
    if (running) {
        // Don't delete or stop the server - it's managed by FlexiFi
        server = nullptr;
        running = false;
        ESP_LOGI(TAG, "HTTP server routes cleared");
    }
}

bool LumicoreHTTPServer::isRunning() const {
    return running;
}

void LumicoreHTTPServer::setupRoutes() {
    // Root endpoint
    server->on("/", HTTP_GET, [this](AsyncWebServerRequest* request) {
        logRequest(request, "Root");
        handleRoot(request);
    });

    // Configuration API endpoint
    server->on("/api/v1/config", HTTP_GET, [this](AsyncWebServerRequest* request) {
        logRequest(request, "Config API");
        handleConfig(request);
    });

    // LED control endpoint
    server->on("/api/v1/led", HTTP_POST, [this](AsyncWebServerRequest* request) {
        logRequest(request, "LED Control");
        handleLEDControl(request);
    });

    // Note: Captive portal URLs are handled by WiFiManager's internal server
    // Our HTTP server only starts after WiFi is connected

    // Handle 404
    server->onNotFound([this](AsyncWebServerRequest* request) {
        logRequest(request, "Not Found");
        request->send(404, "text/plain", "Not found");
    });
}

void LumicoreHTTPServer::handleRoot(AsyncWebServerRequest* request) {
    String deviceInfo = getDeviceInfo();
    String response = "Lumicore RGB LED Controller\n" + deviceInfo + "\nStatus: Online";
    request->send(200, "text/plain", response);
}

void LumicoreHTTPServer::handleConfig(AsyncWebServerRequest* request) {
    JsonDocument doc;

    // Device information
    doc["device_name"] = "lumicore";
    doc["free_heap"] = ESP.getFreeHeap();
    doc["chip_model"] = ESP.getChipModel();
    doc["chip_cores"] = ESP.getChipCores();
    doc["flash_size"] = ESP.getFlashChipSize();

    // mDNS information
    if (mdnsService) {
        doc["mdns_name"] = mdnsService->getMDNSName();
    }

    // WiFi information
    if (wifiManager) {
        String ip, ssid;
        bool connected = wifiManager->getConnectionStatus(ip, ssid);
        doc["wifi_connected"] = connected;
        doc["ip_address"] = ip;
        doc["wifi_ssid"] = ssid;
    }

    // LED information
    if (ledController) {
        doc["led_count"] = ledController->getLEDCount();
        doc["led_pin"] = ledController->getLEDPin();
        doc["brightness"] = ledController->getBrightness();
        doc["rainbow_mode"] = ledController->getRainbowMode();
    }

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void LumicoreHTTPServer::handleLEDControl(AsyncWebServerRequest* request) {
    if (!ledController) {
        request->send(500, "application/json", "{\"error\":\"LED controller not available\"}");
        return;
    }

    int brightness = -1;
    bool rainbow = false;
    bool hasChanges = false;

    if (request->hasParam("brightness", true)) {
        brightness = request->getParam("brightness", true)->value().toInt();
        if (brightness >= 0 && brightness <= 255) {
            ledController->setBrightness(brightness);
            hasChanges = true;
        }
    }

    if (request->hasParam("rainbow", true)) {
        rainbow = request->getParam("rainbow", true)->value() == "true";
        ledController->setRainbowMode(rainbow);
        hasChanges = true;
    }

    if (hasChanges) {
        request->send(200, "application/json", "{\"status\":\"success\"}");
    } else {
        request->send(400, "application/json", "{\"error\":\"No valid parameters provided\"}");
    }
}

void LumicoreHTTPServer::handleNotFound(AsyncWebServerRequest* request) {
    request->send(404, "text/plain", "Not found");
}

String LumicoreHTTPServer::getDeviceInfo() const {
    String info = "";

    if (mdnsService) {
        info += "Device: " + mdnsService->getMDNSName() + "\n";
    }

    if (wifiManager) {
        String ip, ssid;
        if (wifiManager->getConnectionStatus(ip, ssid)) {
            info += "IP: " + ip + "\n";
            info += "WiFi: " + ssid;
        } else {
            info += "WiFi: Disconnected";
        }
    }

    return info;
}

bool LumicoreHTTPServer::validateLEDRequest(AsyncWebServerRequest* request,
                                            int& brightness,
                                            bool& rainbow) {
    brightness = -1;
    rainbow = false;
    bool valid = false;

    if (request->hasParam("brightness", true)) {
        brightness = request->getParam("brightness", true)->value().toInt();
        if (brightness >= 0 && brightness <= 255) {
            valid = true;
        }
    }

    if (request->hasParam("rainbow", true)) {
        String rainbowStr = request->getParam("rainbow", true)->value();
        rainbow = (rainbowStr == "true" || rainbowStr == "1");
        valid = true;
    }

    return valid;
}

void LumicoreHTTPServer::logRequest(AsyncWebServerRequest* request, const String& handler) const {
    String clientIP = request->client()->remoteIP().toString();
    String method = "";

    // Convert HTTP method to string
    switch (request->method()) {
        case HTTP_GET:
            method = "GET";
            break;
        case HTTP_POST:
            method = "POST";
            break;
        case HTTP_PUT:
            method = "PUT";
            break;
        case HTTP_DELETE:
            method = "DELETE";
            break;
        case HTTP_OPTIONS:
            method = "OPTIONS";
            break;
        case HTTP_HEAD:
            method = "HEAD";
            break;
        default:
            method = "UNKNOWN";
            break;
    }

    String url = request->url();

    // Main request logging
    ESP_LOGI(TAG,
             "%s %s (%s) from %s",
             method.c_str(),
             url.c_str(),
             handler.c_str(),
             clientIP.c_str());

    // Log User-Agent for captive portal debugging
    if (request->hasHeader("User-Agent")) {
        String userAgent = request->getHeader("User-Agent")->value();
        if (url.indexOf("hotspot-detect") >= 0 || url.indexOf("success.html") >= 0 ||
            url.indexOf("generate_204") >= 0) {
            ESP_LOGD(TAG, "User-Agent: %s", userAgent.c_str());
        }
    }

    // Log query parameters if present
    if (request->params() > 0) {
        ESP_LOGD(TAG, "Request has %d parameters:", request->params());
        for (int i = 0; i < request->params(); i++) {
            const AsyncWebParameter* p = request->getParam(i);
            if (p->name() == "password") {
                ESP_LOGD(TAG, "  %s=[HIDDEN]", p->name().c_str());
            } else {
                ESP_LOGD(TAG, "  %s=%s", p->name().c_str(), p->value().c_str());
            }
        }
    }
}