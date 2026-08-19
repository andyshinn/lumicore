# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Lumicore is an ESP32-based RGB LED firmware project using PlatformIO. The project aims to create professional-grade HTTP API-driven RGB LED control with FastLED/NeoPixelBus, dual-core processing, and LUA scripting capabilities.

## Development Commands

### Build and Flash
```bash
# Build the project
pio run

# Build and upload to ESP32
pio run --target upload

# Build for specific environment
pio run -e esp32

# Clean build files
pio run --target clean
```

### Testing
```bash
# Run all tests
pio test

# Run tests for specific environment
pio test -e native

# Run specific test
pio test -f test_name
```

### Monitoring and Debugging
```bash
# Open serial monitor
pio device monitor

# Monitor with baud rate (115200 as configured)
pio device monitor --baud 115200

# List connected devices
pio device list
```

### Environment Management
```bash
# Install/update dependencies
pio pkg update

# Install specific library
pio pkg install --library "library_name"

# Check project status
pio project config
```

## Architecture Overview

### Platform Configuration
- **Target Platform**: ESP32 (Espressif32)
- **Framework**: Arduino
- **Board**: esp32dev
- **Monitor Speed**: 115200 baud
- **Build Type**: Release
- **Python Environment**: Managed via mise (Python latest)

### Key Dependencies (from platformio.ini)
- **ESP32Async/AsyncTCP**: Modern AsyncTCP library from ESP32Async organization
- **ESP32Async/ESPAsyncWebServer**: Updated async web server with merged fixes
- **WiFiManager**: WiFi configuration management
- **FastLED**: High-performance LED control library
- **Improv**: WiFi provisioning protocol
- **ElegantOTA**: Over-the-air update functionality
- **NeoPixelBus**: Alternative LED control library (better ESP32-S3 compatibility)

### Dual-Core Architecture Strategy
Based on the design documentation, the project follows a dual-core approach:
- **Core 0 (Protocol CPU)**: WiFi, HTTP server, WebSocket, MQTT
- **Core 1 (Application CPU)**: LED operations, real-time processing, sensor data

### Project Structure
```
lumicore/
├── platformio.ini          # PlatformIO configuration
├── mise.toml               # Python environment management
├── requirements.txt        # Python dependencies for PlatformIO
├── src/                    # Main source code (currently empty)
├── include/                # Header files
├── lib/                    # Custom libraries
├── test/                   # Unit tests
└── docs/                   # Documentation
    └── DESIGN.md           # Comprehensive design guide
```

## Development Guidelines

### LED Library Selection
- **ESP32**: FastLED preferred for performance (60 FPS @ 1000 LEDs)
- **ESP32-S3**: NeoPixelBus recommended due to RMT channel limitations
- Consider ESP32-S3 compatibility early in development

### Memory Management
- Reserve ~100KB for LUA scripting
- Pre-allocate LED frame buffers
- Monitor heap fragmentation with `esp_get_minimum_free_heap_size()`
- Use PSRAM for large data structures

### HTTP API Design
- Follow RESTful patterns: `/api/v1/leds`, `/api/v1/effects`, `/api/v1/presets`
- Use WebSocket for real-time updates: `/ws`
- Implement proper error handling and input validation
- Consider rate limiting (max 50 requests/second)

### Security Considerations
- Implement HTTPS for production
- Use secure credential storage in NVS partition
- Validate all API inputs
- Implement role-based access control

## Testing Strategy

### Unit Testing
- Uses Unity framework for embedded testing
- Test files go in `test/` directory
- Run with `pio test` command

### Integration Testing
- API testing via HTTP requests
- Hardware-in-loop testing for LED functionality
- Performance testing for dual-core operations

## Development Workflow

1. **Initial Setup**: Ensure PlatformIO is installed and configured
2. **Environment**: Use mise for Python environment management
3. **Build**: Always test build before implementing features
4. **Testing**: Write unit tests for core functionality
5. **Documentation**: Update design docs for major architectural changes

## Common Issues and Solutions

### ESP32-S3 Compatibility
- FastLED has limited RMT channels (4 vs 8 on ESP32)
- Use NeoPixelBus for better ESP32-S3 support
- Manual channel management may be required

### Memory Management
- Monitor available heap space regularly
- Use static allocation for LED buffers when possible
- Consider memory pools for frequent allocations

### Performance Optimization
- Implement proper task priorities (WiFi: 23, LED: 3-5, HTTP: 2)
- Use shared memory with semaphores for inter-core communication
- Target 60 FPS for LED operations

## Key Files to Understand

- `docs/DESIGN.md`: Comprehensive architectural guidance and implementation details
- `platformio.ini`: Build configuration and dependencies
- `mise.toml`: Python environment specification
- `requirements.txt`: PlatformIO Python dependencies