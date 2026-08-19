#include "wifi_manager.h"
#include "config.h"
#include "esp32-hal-log.h"

static const char* TAG = "WIFI_MANAGER";

LumicoreWiFiManager::LumicoreWiFiManager()
    : webServer(nullptr),
      portal(nullptr),
      improvService(nullptr),
      apName("Lumicore-Setup"),
      apPassword(WIFI_AP_PASSWORD),
      configTimeout(300000),  // 5 minutes in milliseconds
      connectionState(false),
      currentIP(""),
      currentSSID(""),
      lastConnectionState(false) {
}

LumicoreWiFiManager::~LumicoreWiFiManager() {
    if (improvService) {
        delete improvService;
        improvService = nullptr;
    }
    if (portal) {
        delete portal;
        portal = nullptr;
    }
    if (webServer) {
        delete webServer;
        webServer = nullptr;
    }
}

bool LumicoreWiFiManager::begin() {
    ESP_LOGI(TAG, "Setting up WiFi with FlexiFi...");

    // Create AsyncWebServer instance on port 80
    webServer = new AsyncWebServer(80);
    
    if (!webServer) {
        ESP_LOGE(TAG, "Failed to create web server");
        return false;
    }

    // Create FlexiFi portal instance
    portal = new Flexifi(webServer);
    
    if (!portal) {
        ESP_LOGE(TAG, "Failed to create FlexiFi portal");
        return false;
    }

    // Configure portal template
    portal->setTemplate("modern");
    
    // Set portal timeout
    portal->setPortalTimeout(configTimeout);
    
    // Setup event callbacks
    setupCallbacks();
    
    ESP_LOGI(TAG, "FlexiFi initialized");
    ESP_LOGI(TAG, "AP Name: %s", apName.c_str());
    if (apPassword.length() > 0) {
        ESP_LOGI(TAG, "AP Password: %s", apPassword.c_str());
    }
    
    // Try to load saved configuration
    if (portal->loadConfig()) {
        ESP_LOGI(TAG, "Found saved WiFi configuration");
        
        // Try to connect with saved credentials
        String savedSSID = portal->getConnectedSSID();
        ESP_LOGI(TAG, "Attempting to connect to: %s", savedSSID.c_str());
        
        // Set a timeout for connection attempt
        unsigned long connectStart = millis();
        WiFi.begin();
        
        while (WiFi.status() != WL_CONNECTED && millis() - connectStart < 10000) {
            delay(100);
        }
        
        if (WiFi.status() == WL_CONNECTED) {
            ESP_LOGI(TAG, "Connected using saved credentials");
            connectionState = true;
            currentIP = WiFi.localIP().toString();
            currentSSID = WiFi.SSID();
            ESP_LOGI(TAG, "IP Address: %s", currentIP.c_str());
        } else {
            ESP_LOGI(TAG, "Failed to connect with saved credentials");
            ESP_LOGI(TAG, "Starting captive portal...");
            portal->startPortal(apName.c_str(), apPassword.c_str());
        }
    } else {
        ESP_LOGI(TAG, "No saved configuration found");
        ESP_LOGI(TAG, "Starting captive portal...");
        portal->startPortal(apName.c_str(), apPassword.c_str());
    }
    
    // Start the web server
    webServer->begin();
    ESP_LOGI(TAG, "Web server started on port 80");
    
    return true;
}

void LumicoreWiFiManager::process() {
    if (portal) {
        portal->loop();
    }
    
    // Process Improv service
    if (improvService) {
        improvService->process();
    }
    
    // Update our connection state
    updateConnectionInfo();
}

bool LumicoreWiFiManager::isConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

String LumicoreWiFiManager::getIP() const {
    return currentIP;
}

String LumicoreWiFiManager::getSSID() const {
    return currentSSID;
}

void LumicoreWiFiManager::setAPCredentials(const String& name, const String& password) {
    apName = name;
    apPassword = password;
}

void LumicoreWiFiManager::setConfigPortalTimeout(int timeout) {
    configTimeout = timeout;
}

bool LumicoreWiFiManager::getConnectionStatus(String& ip, String& ssid) const {
    ip = currentIP;
    ssid = currentSSID;
    return isConnected();
}

AsyncWebServer* LumicoreWiFiManager::getWebServer() {
    return webServer;
}

bool LumicoreWiFiManager::isPortalActive() const {
    return portal ? portal->isPortalActive() : false;
}

void LumicoreWiFiManager::updateConnectionInfo() {
    bool currentState = isConnected();
    
    // Check if connection state changed
    if (currentState != lastConnectionState) {
        lastConnectionState = currentState;
        
        if (currentState) {
            // Connected
            currentIP = WiFi.localIP().toString();
            currentSSID = WiFi.SSID();
            connectionState = true;
            
            ESP_LOGI(TAG, "WiFi connected");
            ESP_LOGI(TAG, "SSID: %s", currentSSID.c_str());
            ESP_LOGI(TAG, "IP Address: %s", currentIP.c_str());
        } else {
            // Disconnected
            currentIP = "";
            currentSSID = "";
            connectionState = false;
            
            ESP_LOGW(TAG, "WiFi disconnected");
        }
    }
}

void LumicoreWiFiManager::setupCallbacks() {
    if (!portal) return;
    
    // Portal events
    portal->onPortalStart([]() {
        ESP_LOGI(TAG, "✓ Portal started");
        ESP_LOGI(TAG, "Connect to WiFi network and open browser to: http://192.168.4.1");
    });
    
    portal->onPortalStop([]() {
        ESP_LOGI(TAG, "✓ Portal stopped");
    });
    
    // WiFi events
    portal->onWiFiConnect([this](const String& ssid) {
        ESP_LOGI(TAG, "✓ Connected to WiFi: %s", ssid.c_str());
        
        // Update our state
        connectionState = true;
        currentIP = WiFi.localIP().toString();
        currentSSID = ssid;
        
        ESP_LOGI(TAG, "IP Address: %s", currentIP.c_str());
        
        // Stop portal after successful connection
        portal->stopPortal();
    });
    
    portal->onWiFiDisconnect([this]() {
        ESP_LOGW(TAG, "✗ WiFi disconnected");
        
        // Update our state
        connectionState = false;
        currentIP = "";
        currentSSID = "";
        
        // Optionally restart portal after a delay
        // For now, manual restart required
    });
    
    portal->onConnectStart([](const String& ssid) {
        ESP_LOGI(TAG, "→ Connecting to: %s", ssid.c_str());
    });
    
    portal->onConnectFailed([](const String& ssid) {
        ESP_LOGE(TAG, "✗ Failed to connect to: %s", ssid.c_str());
    });
    
    portal->onScanComplete([](int networkCount) {
        ESP_LOGI(TAG, "Found %d WiFi networks", networkCount);
    });
    
    portal->onConfigSave([](const String& ssid, const String& password) {
        ESP_LOGI(TAG, "Configuration saved for: %s", ssid.c_str());
    });
}

void LumicoreWiFiManager::enableImprov(bool enable) {
    if (enable && !improvService) {
        ESP_LOGI(TAG, "Enabling Improv WiFi provisioning");
        improvService = new LumicoreImprovService();
        
        if (improvService) {
            setupImprovCallbacks();
            improvService->begin();
        }
    } else if (!enable && improvService) {
        ESP_LOGI(TAG, "Disabling Improv WiFi provisioning");
        improvService->stop();
        delete improvService;
        improvService = nullptr;
    }
}

bool LumicoreWiFiManager::isImprovEnabled() const {
    return improvService && improvService->isEnabled();
}

void LumicoreWiFiManager::setImprovDeviceInfo(const String& name, const String& version, const String& chipFamily) {
    if (improvService) {
        improvService->setDeviceInfo(name, version, chipFamily);
    }
}

void LumicoreWiFiManager::setupImprovCallbacks() {
    if (!improvService) return;
    
    // Set provisioning callback
    improvService->setProvisioningCallback([this](const String& ssid, const String& password) {
        this->handleImprovProvisioning(ssid, password);
    });
    
    // Set identify callback (could blink LED, etc.)
    improvService->setIdentifyCallback([]() {
        ESP_LOGI(TAG, "Improv identify request received");
        // TODO: Add visual identification (LED blink, etc.)
    });
    
    // Set error callback
    improvService->setErrorCallback([](improv::Error error) {
        ESP_LOGE(TAG, "Improv error occurred: %d", error);
    });
}

void LumicoreWiFiManager::handleImprovProvisioning(const String& ssid, const String& password) {
    ESP_LOGI(TAG, "Improv provisioning request - SSID: %s", ssid.c_str());
    
    // Attempt to connect to the provided network
    WiFi.begin(ssid.c_str(), password.c_str());
    
    // Wait for connection with timeout
    unsigned long connectStart = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - connectStart < 10000) {
        delay(100);
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        ESP_LOGI(TAG, "Improv provisioning successful");
        
        // Update connection state
        connectionState = true;
        currentIP = WiFi.localIP().toString();
        currentSSID = ssid;
        
        // Set Improv state to provisioned
        if (improvService) {
            improvService->setState(improv::STATE_PROVISIONED);
        }
        
        // Save configuration using portal (if available)
        if (portal) {
            // Note: FlexiFi handles config saving automatically
            portal->saveConfig();
        }
        
        ESP_LOGI(TAG, "IP Address: %s", currentIP.c_str());
    } else {
        ESP_LOGE(TAG, "Improv provisioning failed");
        
        // Set Improv error
        if (improvService) {
            improvService->setError(improv::ERROR_UNABLE_TO_CONNECT);
        }
    }
}