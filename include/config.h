#ifndef CONFIG_H
#define CONFIG_H

// ========================================
// System Configuration
// ========================================

// Device identification
#define DEVICE_NAME "lumicore"
#define DEVICE_VERSION "1.0.0"

// ========================================
// Hardware Configuration
// ========================================

// LED Hardware limits
#define MAX_LEDS 1000
#define DEFAULT_NUM_LEDS 100
#define DEFAULT_LED_PIN 2
#define DEFAULT_BRIGHTNESS 128

// ========================================
// Network Configuration
// ========================================

// HTTP Server
#define HTTP_SERVER_PORT 80  // FlexiFi properly handles port 80 handoff

// WiFi Access Point
#define WIFI_AP_SSID DEVICE_NAME
#define WIFI_AP_PASSWORD "lumicore123"

// mDNS
#define MDNS_SERVICE_NAME DEVICE_NAME

// ========================================
// Task Configuration
// ========================================

// Task priorities (higher number = higher priority)
#define LED_TASK_PRIORITY 3
#define HTTP_TASK_PRIORITY 2
#define WIFI_TASK_PRIORITY 23  // WiFi needs high priority

// Task stack sizes (in bytes)
#define LED_TASK_STACK_SIZE 4096
#define HTTP_TASK_STACK_SIZE 8192

// Task core assignments
#define LED_TASK_CORE 1        // Application CPU
#define HTTP_TASK_CORE 0       // Protocol CPU

// ========================================
// Timing Configuration
// ========================================

// Status reporting intervals (milliseconds)
#define SERIAL_STATUS_INTERVAL_MS 30 * 1000 // How often to report status over serial
#define LED_FPS_REPORT_INTERVAL_MS 60 * 1000 // How often to report LED FPS
#define HEAP_REPORT_INTERVAL_MS 120 * 1000 // How often to report heap status

// LED timing
#define LED_TASK_DELAY_MS 10              // Delay between LED updates (~100 FPS)
#define LED_EFFECT_TIMEOUT_MS 60000       // Effect timeout before fallback

// WiFi timing
#define WIFI_CONNECT_TIMEOUT_MS 30000     // WiFi connection timeout
#define WIFI_RECONNECT_DELAY_MS 5000      // Delay between reconnection attempts

// ========================================
// Debug Configuration
// ========================================

// Enable/disable debug output
#define DEBUG_SERIAL_OUTPUT 1
#define DEBUG_LED_FPS 1
#define DEBUG_HEAP_STATUS 1
#define DEBUG_WIFI_STATUS 1
#define DEBUG_HTTP_REQUESTS 0

// Serial configuration
#define SERIAL_BAUD_RATE 115200

// ========================================
// Storage Configuration
// ========================================

// Configuration file paths
#define CONFIG_DEVICE_PATH "/config/device.json"
#define CONFIG_STATE_PATH "/config/current_state.json"
#define CONFIG_PRESETS_PATH "/config/presets.json"
#define CONFIG_EFFECTS_PATH "/config/effects.json"

// ========================================
// Memory Configuration
// ========================================

// Buffer sizes
#define JSON_BUFFER_SIZE 4096
#define WS_BUFFER_SIZE 1024

// Memory thresholds
#define MIN_FREE_HEAP_WARNING 20000       // Warn if heap drops below this
#define MIN_FREE_HEAP_CRITICAL 10000      // Critical if heap drops below this

#endif // CONFIG_H
