# ESP32 Captive Portal WiFi Provisioning Guide

## Overview
This guide covers implementing WiFi provisioning on ESP32 using captive portals that automatically appear on macOS (and other devices) when connecting to an unconfigured ESP32.

## How macOS Captive Portal Detection Works

### Detection Process
1. macOS connects to the ESP32's SoftAP (Access Point)
2. macOS attempts to reach Apple's connectivity check URLs:
   - `http://captive.apple.com/hotspot-detect.html`
   - `http://www.apple.com/library/test/success.html`
3. If these requests fail or return redirects, macOS opens the captive portal interface
4. User configures WiFi credentials through the web interface
5. ESP32 switches from SoftAP mode to station mode with new credentials

### Apple Documentation References
- [Captive Network Support](https://developer.apple.com/library/archive/documentation/NetworkingInternet/Conceptual/NetworkingOverview/CaptivePortalSupport/CaptivePortalSupport.html)
- [Technical Q&A QA1760: Captive Portal Detection](https://developer.apple.com/library/archive/qa/qa1760/_index.html)

## PlatformIO Implementation Options

### Option 1: WiFiManager Library (Recommended)
**PlatformIO Library Dependencies:**
```ini
[env:esp32]
platform = espressif32
framework = arduino
lib_deps = 
    tzapu/WiFiManager@^0.16.0
    me-no-dev/ESPAsyncWebServer@^1.2.3
```

**Basic Implementation:**
```cpp
#include <WiFiManager.h>

void setup() {
    Serial.begin(115200);
    
    WiFiManager wm;
    
    // Reset settings for testing
    // wm.resetSettings();
    
    // Auto-connect or start config portal
    bool res = wm.autoConnect("ESP32-Setup", "password123");
    
    if(!res) {
        Serial.println("Failed to connect");
        ESP.restart();
    } else {
        Serial.println("Connected to WiFi");
    }
}
```

### Option 2: Manual Implementation
**PlatformIO Library Dependencies:**
```ini
[env:esp32]
platform = espressif32
framework = arduino
lib_deps = 
    me-no-dev/ESPAsyncWebServer@^1.2.3
    ESP Async WebServer@^1.2.3
```

**Manual Captive Portal Implementation:**
```cpp
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>

DNSServer dnsServer;
AsyncWebServer server(80);

void setup() {
    Serial.begin(115200);
    
    // Start SoftAP
    WiFi.softAP("ESP32-Setup", "password123");
    IPAddress IP = WiFi.softAPIP();
    Serial.print("AP IP address: ");
    Serial.println(IP);
    
    // Start DNS server (redirects all domains to ESP32)
    dnsServer.start(53, "*", IP);
    
    // Captive portal handlers
    server.onNotFound([](AsyncWebServerRequest *request){
        request->redirect("http://192.168.4.1/");
    });
    
    // Main config page
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
        String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>ESP32 WiFi Setup</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
</head>
<body>
    <h1>WiFi Configuration</h1>
    <form action="/save" method="POST">
        <label>WiFi Network:</label><br>
        <input type="text" name="ssid" required><br><br>
        <label>Password:</label><br>
        <input type="password" name="password"><br><br>
        <input type="submit" value="Save & Connect">
    </form>
</body>
</html>
        )";
        request->send(200, "text/html", html);
    });
    
    // Save credentials
    server.on("/save", HTTP_POST, [](AsyncWebServerRequest *request){
        String ssid = request->arg("ssid");
        String password = request->arg("password");
        
        // Save to preferences/EEPROM here
        
        request->send(200, "text/html", "Credentials saved! Device will restart.");
        
        // Connect to new WiFi
        WiFi.begin(ssid.c_str(), password.c_str());
        delay(1000);
        ESP.restart();
    });
    
    server.begin();
}

void loop() {
    dnsServer.processNextRequest();
}
```

## Key Technical Requirements

### DNS Redirection
- ESP32 must run a DNS server that redirects ALL domain queries to itself
- This ensures macOS's connectivity checks fail and trigger captive portal

### Web Server Requirements
- Handle `onNotFound` requests with redirects to main config page
- Serve HTML form for WiFi credential input
- Process form submissions to save credentials

### macOS Connectivity Check URLs
Handle these specific URLs that macOS checks:
- `http://captive.apple.com/hotspot-detect.html`
- `http://www.apple.com/library/test/success.html`
- `http://www.apple.com/`

### SoftAP Configuration
```cpp
// Default SoftAP settings
WiFi.softAP("ESP32-Setup", "password123");
// IP: 192.168.4.1
// Subnet: 255.255.255.0
```

## Advanced Features

### Custom Parameters
```cpp
// With WiFiManager
WiFiManagerParameter custom_field("server", "Server Address", "192.168.1.100", 40);
wm.addParameter(&custom_field);
```

### Credential Storage
```cpp
#include <Preferences.h>

Preferences preferences;

void saveCredentials(String ssid, String password) {
    preferences.begin("wifi", false);
    preferences.putString("ssid", ssid);
    preferences.putString("password", password);
    preferences.end();
}

void loadCredentials() {
    preferences.begin("wifi", true);
    String ssid = preferences.getString("ssid", "");
    String password = preferences.getString("password", "");
    preferences.end();
}
```

## Testing Process

1. Flash ESP32 with captive portal code
2. Connect macOS to "ESP32-Setup" WiFi network
3. macOS should automatically open captive portal
4. Configure WiFi credentials through the web interface
5. ESP32 connects to specified network and exits SoftAP mode

## Troubleshooting

### Portal Doesn't Appear
- Check DNS server is running and redirecting
- Verify `onNotFound` handler redirects properly
- Ensure SoftAP is broadcasting

### Connection Issues
- Verify WiFi credentials are correct
- Check signal strength
- Add connection timeout handling

### macOS Specific Issues
- Some versions cache DNS, may need to forget/reconnect
- Test with different browsers if web interface doesn't load

## Additional Resources

- [WiFiManager Documentation](https://github.com/tzapu/WiFiManager)
- [ESP32 Arduino Core WiFi Documentation](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html)
- [ESPAsyncWebServer Documentation](https://github.com/me-no-dev/ESPAsyncWebServer)