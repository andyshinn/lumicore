# WiFiManager Captive Portal Customization

WiFiManager v2.0.17 provides several methods to customize the captive portal appearance and functionality.

## Available Customization Methods

### 1. Basic Customization

```cpp
// Set portal title
wifiManager->setTitle("Lumicore RGB Controller");

// Set custom AP name and password
wifiManager->autoConnect("Lumicore-Setup", "lumicore123");

// Set portal timeout
wifiManager->setConfigPortalTimeout(300); // 5 minutes

// Custom IP configuration
wifiManager->setAPStaticIPConfig(
    IPAddress(192, 168, 4, 1),
    IPAddress(192, 168, 4, 1),
    IPAddress(255, 255, 255, 0)
);
```

### 2. HTML/CSS Customization

```cpp
// Add custom CSS
const char* customCSS = R"(
<style>
  body {
    background-color: #1a1a2e;
    color: #eee;
    font-family: 'Arial', sans-serif;
  }
  .c {
    background-color: #16213e;
    border: 1px solid #0f3460;
    border-radius: 10px;
  }
  button {
    background-color: #e94560;
    color: white;
    border: none;
    border-radius: 5px;
    padding: 10px 20px;
    cursor: pointer;
  }
  button:hover {
    background-color: #c13651;
  }
  input[type='text'], input[type='password'] {
    background-color: #0f3460;
    color: white;
    border: 1px solid #533483;
    border-radius: 5px;
    padding: 8px;
  }
  a {
    color: #e94560;
  }
  .q {
    background-color: #0f3460;
  }
</style>
)";

wifiManager->setCustomHeadElement(customCSS);
```

### 3. Custom HTML Elements

```cpp
// Add custom HTML to the head section
const char* customHead = R"(
<meta name="viewport" content="width=device-width, initial-scale=1">
<link rel="icon" type="image/png" href="data:image/png;base64,iVBORw0KGgo...">
<style>
  /* Your custom CSS here */
</style>
)";
wifiManager->setCustomHeadElement(customHead);

// Add custom HTML elements to the configuration form
const char* customHTML = R"(
<br/><br/>
<p style='text-align:center;'>
  <img src='data:image/svg+xml;base64,...' width='200'>
</p>
<hr>
<p>Welcome to Lumicore RGB Controller Setup</p>
<p>Please select your WiFi network and enter the password.</p>
)";

// Create custom parameters
WiFiManagerParameter custom_text("<p>Custom text here</p>");
wifiManager->addParameter(&custom_text);
```

### 4. Menu Customization

```cpp
// Customize which menu items to show
std::vector<const char*> menu = {"wifi", "info", "param", "sep", "restart", "exit"};
wifiManager->setMenu(menu);

// Or use predefined menu sets
wifiManager->setMenu(MENU_WIFI); // Only WiFi config
// wifiManager->setMenu(MENU_WIFINOSCAN); // WiFi config without scan
// wifiManager->setMenu(MENU_INFO); // Only info page
// wifiManager->setMenu(MENU_PARAM); // Only custom parameters
// wifiManager->setMenu(MENU_CLOSE); // Only close
// wifiManager->setMenu(MENU_RESTART); // Only restart
// wifiManager->setMenu(MENU_EXIT); // Only exit
```

### 5. Custom Parameters

```cpp
// Add custom configuration parameters
WiFiManagerParameter custom_device_name("device_name", "Device Name", "My Lumicore", 40);
WiFiManagerParameter custom_led_count("led_count", "Number of LEDs", "100", 4);

wifiManager->addParameter(&custom_device_name);
wifiManager->addParameter(&custom_led_count);

// In save callback, retrieve values
String deviceName = custom_device_name.getValue();
int ledCount = atoi(custom_led_count.getValue());
```

### 6. Dark Theme Example

```cpp
const char* darkThemeCSS = R"(
<style>
  body {
    background: linear-gradient(135deg, #1e3c72 0%, #2a5298 100%);
    color: #fff;
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
  }
  .c {
    background: rgba(255, 255, 255, 0.1);
    backdrop-filter: blur(10px);
    border: 1px solid rgba(255, 255, 255, 0.2);
    border-radius: 15px;
    box-shadow: 0 8px 32px 0 rgba(31, 38, 135, 0.37);
    padding: 20px;
    margin: 20px;
  }
  h1, h2, h3 {
    color: #fff;
    text-shadow: 2px 2px 4px rgba(0,0,0,0.3);
  }
  button {
    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
    color: white;
    border: none;
    border-radius: 25px;
    padding: 12px 30px;
    font-size: 16px;
    font-weight: bold;
    cursor: pointer;
    transition: all 0.3s ease;
    box-shadow: 0 4px 15px 0 rgba(31, 38, 135, 0.2);
  }
  button:hover {
    transform: translateY(-2px);
    box-shadow: 0 6px 20px 0 rgba(31, 38, 135, 0.4);
  }
  input[type='text'], input[type='password'], select {
    background: rgba(255, 255, 255, 0.1);
    color: white;
    border: 1px solid rgba(255, 255, 255, 0.3);
    border-radius: 10px;
    padding: 10px;
    width: 100%;
    box-sizing: border-box;
    backdrop-filter: blur(5px);
  }
  input[type='text']::placeholder, input[type='password']::placeholder {
    color: rgba(255, 255, 255, 0.6);
  }
  .q {
    background: rgba(255, 255, 255, 0.15);
    border-radius: 10px;
    margin: 5px 0;
    padding: 10px;
  }
  a {
    color: #a8dadc;
    text-decoration: none;
  }
  a:hover {
    text-decoration: underline;
  }
  .msg {
    background: rgba(255, 255, 255, 0.2);
    border-radius: 10px;
    padding: 15px;
    margin: 10px 0;
  }
</style>
)";

wifiManager->setCustomHeadElement(darkThemeCSS);
```

### 7. Complete Implementation Example

```cpp
void setupCustomWiFiManager() {
    WiFiManager wifiManager;
    
    // Basic settings
    wifiManager.setTitle("Lumicore RGB Controller");
    wifiManager.setConfigPortalTimeout(300);
    
    // Dark theme
    wifiManager.setCustomHeadElement(darkThemeCSS);
    
    // Custom menu
    std::vector<const char*> menu = {"wifi", "info", "sep", "restart"};
    wifiManager.setMenu(menu);
    
    // Custom parameters
    WiFiManagerParameter custom_device_name("device", "Device Name", "Living Room", 40);
    WiFiManagerParameter custom_led_count("leds", "LED Count", "100", 5);
    WiFiManagerParameter custom_brightness("bright", "Brightness (0-255)", "128", 3);
    
    wifiManager.addParameter(&custom_device_name);
    wifiManager.addParameter(&custom_led_count);
    wifiManager.addParameter(&custom_brightness);
    
    // Custom HTML info
    WiFiManagerParameter custom_info("<hr><p style='text-align:center;'><b>Lumicore Setup</b></p>");
    wifiManager.addParameter(&custom_info);
    
    // Save callback
    wifiManager.setSaveConfigCallback([](){
        // Save custom parameters
    });
    
    // Start portal
    wifiManager.autoConnect("Lumicore-Setup", "lumicore123");
}
```

## Notes

- Keep custom HTML/CSS minimal to ensure compatibility across devices
- Test on multiple devices (phones, tablets, computers)
- Consider mobile-first design
- Use inline styles or `<style>` tags as external CSS files aren't supported
- Base64 encode images for inline use
- WiFiManager serves pages from program memory, so keep content size reasonable