#include <Arduino.h>

#include "config.h"
#include "esp32-hal-log.h"
#include "http_server.h"
#include "led_controller.h"
#include "mdns_service.h"
#include "storage/config_manager.h"
#include "storage/filesystem_manager.h"
#include "wifi_manager.h"

static const char *TAG = "MAIN";

// Component instances
LumicoreFileSystem fileSystem;
LumicoreConfigManager configManager(&fileSystem);
LumicoreWiFiManager wifiManager;
LumicoreMDNSService mdnsService;
LumicoreHTTPServer httpServer(HTTP_SERVER_PORT);
LumicoreLEDController ledController;

// Task handles
TaskHandle_t networkTaskHandle;
TaskHandle_t ledTaskHandle;
TaskHandle_t statusTaskHandle;

// Status tracking
unsigned long lastStatusPrint = 0;

// Function declarations
void networkTask(void *parameter);
void ledTask(void *parameter);
void statusTask(void *parameter);

void setup() {
    Serial.begin(SERIAL_BAUD_RATE);

// Configure ESP-IDF logging levels
#ifdef DEBUG
    esp_log_level_set("*", ESP_LOG_DEBUG);              // Default debug level for all components
    esp_log_level_set("HTTP_SERVER", ESP_LOG_INFO);     // HTTP requests at INFO level
    esp_log_level_set("WIFI_MANAGER", ESP_LOG_INFO);    // WiFi events at INFO level
    esp_log_level_set("FILESYSTEM", ESP_LOG_INFO);      // FileSystem at INFO level
    esp_log_level_set("CONFIG_MANAGER", ESP_LOG_INFO);  // Config at INFO level
    esp_log_level_set("MAIN", ESP_LOG_INFO);            // Main app at INFO level
#else
    esp_log_level_set("*", ESP_LOG_WARN);  // Only warnings and errors in release
#endif

    ESP_LOGI(TAG, "Lumicore RGB LED Controller Starting...");

    // Initialize filesystem
    if (!fileSystem.begin()) {
        ESP_LOGE(TAG, "Failed to initialize filesystem");
        ESP.restart();
    }

    // Initialize configuration manager
    if (!configManager.begin()) {
        ESP_LOGE(TAG, "Failed to initialize configuration manager");
        ESP.restart();
    }

    // Initialize LED controller with config values
    int ledCount = configManager.getLEDCount();
    int ledPin = configManager.getLEDPin();

    if (!ledController.begin(ledCount, ledPin)) {
        ESP_LOGE(TAG, "Failed to initialize LED controller");
        ESP.restart();
    }

    // Set brightness from config
    ledController.setBrightness(configManager.getBrightness());

    // Configure WiFi manager
    String deviceName = configManager.getDeviceName();
    String apName = deviceName + "-Setup";
    wifiManager.setAPCredentials(apName, WIFI_AP_PASSWORD);
    wifiManager.setConfigPortalTimeout(300000);  // 5 minutes in milliseconds
    
    // Enable Improv WiFi provisioning
    wifiManager.enableImprov(true);
    wifiManager.setImprovDeviceInfo(deviceName, "1.0.0", "ESP32");

    // Register components with HTTP server
    httpServer.setWiFiManager(&wifiManager);
    httpServer.setMDNSService(&mdnsService);
    httpServer.setLEDController(&ledController);

    // Create dual-core tasks
    xTaskCreatePinnedToCore(networkTask,         // Function
                            "NetworkTask",       // Name
                            HTTP_TASK_STACK_SIZE,// Stack size
                            NULL,                // Parameters
                            HTTP_TASK_PRIORITY,  // Priority
                            &networkTaskHandle,  // Handle
                            HTTP_TASK_CORE       // Core 0 - Protocol CPU
    );

    xTaskCreatePinnedToCore(ledTask,         // Function
                            "LEDTask",       // Name
                            LED_TASK_STACK_SIZE, // Stack size
                            NULL,            // Parameters
                            LED_TASK_PRIORITY,   // Priority
                            &ledTaskHandle,  // Handle
                            LED_TASK_CORE        // Core 1 - Application CPU
    );

    xTaskCreatePinnedToCore(statusTask,         // Function
                            "StatusTask",       // Name
                            2048,               // Stack size
                            NULL,               // Parameters
                            1,                  // Priority
                            &statusTaskHandle,  // Handle
                            0                   // Core 0 - Protocol CPU
    );

    ESP_LOGI(TAG, "Tasks created successfully");
}

void loop() {
    // Main loop runs on Core 1, but tasks handle everything
    vTaskDelay(pdMS_TO_TICKS(1000));
}

// Core 0: Network and HTTP handling
void networkTask(void *parameter) {
    ESP_LOGI(TAG, "Network task starting on Core 0");

    // Initialize WiFi
    if (!wifiManager.begin()) {
        ESP_LOGE(TAG, "WiFi initialization failed, restarting...");
        ESP.restart();
    }

    // Check if we're in AP mode or connected to WiFi
    if (wifiManager.isConnected()) {
        ESP_LOGI(TAG, "Connected to WiFi network");
    } else {
        ESP_LOGI(TAG, "Running in AP mode - waiting for WiFi configuration");
    }

    // Initialize mDNS
    if (!mdnsService.begin(MDNS_SERVICE_NAME)) {
        ESP_LOGW(TAG, "mDNS initialization failed");
    }

    // Initialize HTTP server routes when WiFi is connected
    // FlexiFi shares its AsyncWebServer instance after portal stops
    if (wifiManager.isConnected() && !wifiManager.isPortalActive()) {
        if (!httpServer.begin()) {
            ESP_LOGW(TAG, "HTTP server initialization failed");
        }
    } else {
        ESP_LOGI(TAG, "Deferring HTTP server start until WiFi is connected and portal stops");
    }

    bool httpServerStarted = wifiManager.isConnected() && !wifiManager.isPortalActive();

    while (true) {
        // Process all network components
        wifiManager.process();
        mdnsService.process();

        // Start HTTP server when WiFi connects and portal stops
        if (wifiManager.isConnected() && !wifiManager.isPortalActive() && !httpServerStarted) {
            ESP_LOGI(TAG, "WiFi connected and portal stopped, setting up HTTP server routes");
            if (httpServer.begin()) {
                httpServerStarted = true;
            } else {
                ESP_LOGW(TAG, "Failed to start HTTP server after WiFi connection");
            }
        }

        // Process HTTP server if it's running
        if (httpServerStarted) {
            httpServer.process();
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// Core 1: LED processing and effects
void ledTask(void *parameter) {
    ESP_LOGI(TAG, "LED task starting on Core 1");

    while (true) {
        // Process LED controller
        ledController.process();

        vTaskDelay(pdMS_TO_TICKS(LED_TASK_DELAY_MS));
    }
}

// Core 0: Status reporting
void statusTask(void *parameter) {
    ESP_LOGI(TAG, "Status task starting on Core 0");

    while (true) {
        unsigned long currentTime = millis();
        if (currentTime - lastStatusPrint >= SERIAL_STATUS_INTERVAL_MS) {
            String ip, ssid;
            bool connected = wifiManager.getConnectionStatus(ip, ssid);

            // Only output status when WiFi is connected
            if (connected) {
                ESP_LOGI(TAG, "=== Lumicore Status ===");
                ESP_LOGI(TAG, "Device Name: %s", configManager.getDeviceName().c_str());
                ESP_LOGI(TAG, "mDNS Name: %s", mdnsService.getMDNSName().c_str());
                ESP_LOGI(TAG, "WiFi Status: Connected");
                ESP_LOGI(TAG, "IP Address: %s", ip.c_str());
                ESP_LOGI(TAG, "SSID: %s", ssid.c_str());
                ESP_LOGI(TAG, "LED Count: %d", ledController.getLEDCount());
                ESP_LOGI(TAG, "Brightness: %d", ledController.getBrightness());
                ESP_LOGI(TAG, "Rainbow Mode: %s", ledController.getRainbowMode() ? "On" : "Off");
                ESP_LOGI(TAG, "Free Heap: %d bytes", ESP.getFreeHeap());
                ESP_LOGI(TAG, "=======================");
            } else {
                // Show AP connection info when waiting for configuration
                IPAddress apIP = WiFi.softAPIP();
                String apName = configManager.getDeviceName() + "-Setup";
                ESP_LOGI(TAG, "=== WiFi Configuration Needed ===");
                ESP_LOGI(TAG, "Connect to WiFi network: %s", apName.c_str());
                ESP_LOGI(TAG, "WiFi Password: %s", WIFI_AP_PASSWORD);
                ESP_LOGI(TAG, "Then open browser to: http://%s", apIP.toString().c_str());
                ESP_LOGI(TAG, "Device Name: %s", configManager.getDeviceName().c_str());
                ESP_LOGI(TAG, "Free Heap: %d bytes", ESP.getFreeHeap());
                ESP_LOGI(TAG, "====================================");
            }

            lastStatusPrint = currentTime;
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
