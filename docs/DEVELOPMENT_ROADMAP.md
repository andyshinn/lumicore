> **Superseded by [DESIGN.md](DESIGN.md).** This is the original PlatformIO/Arduino roadmap, kept for history. Several claims here are wrong.

# Lumicore Development Roadmap

## 📋 Project Overview
ESP32 RGB LED controller firmware with Lua-based effects framework, WiFi provisioning, and web interface.

---

## 🏗️ **CORE FIRMWARE** (Phase 0)

### ✅ **Completed Tasks**
| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #1 | High | ✅ | Update platformio.ini with required dependencies and build environments |
| #2 | High | ✅ | Create basic main.cpp with dual-core task structure |
| #3 | High | ✅ | Implement WiFi configuration using WiFiManager with captive portal for macOS |
| #5 | High | ✅ | Implement basic HTTP server with ESPAsyncWebServer |
| #6 | High | ✅ | Create LED controller configuration endpoint (/api/v1/config) |
| #7 | High | ✅ | Add mDNS support for device discovery |
| #8 | High | ✅ | Implement serial output for mDNS name and WiFi credentials every 10 seconds |
| #9 | Medium | ✅ | Add NeoPixelBus for LED bus control and FastLED for effects/palettes |
| #10 | Medium | ✅ | Implement inter-core communication with semaphores |
| #12 | Low | ✅ | Create build verification and testing workflow |
| #13 | High | ✅ | Refactor WiFi management into separate WiFi module |
| #14 | High | ✅ | Refactor HTTP server into separate HTTP module |
| #15 | High | ✅ | Refactor mDNS functionality into separate mDNS module |
| #16 | High | ✅ | Refactor LED processing into separate LED module |
| #17 | High | ✅ | Update main.cpp to use modular architecture |
| #18 | High | ✅ | Implement macOS automatic WiFi provisioning per docs/WIFI.md |
| #19 | Medium | ✅ | Add HTTP request debug logging for troubleshooting |
| #20 | Medium | ✅ | Migrate logging to ESP-IDF logging system with tags and levels |
| #21 | High | ✅ | Fix HTTP request handler conflicts between WiFiManager and ESPAsyncWebServer |

### 🔄 **Pending Tasks**
| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #4 | High | 🔜 | Add Improv WiFi provisioning support |
| #11 | Medium | ⏳ | Add basic unit tests for core functionality |
| #52 | Medium | 🔜 | Implement proper port 80 handoff from EasyWiFi captive portal to HTTP API server |

---

## 🎨 **LUA EFFECTS FRAMEWORK**

### ✅ **Phase 1: Storage Foundation & File Structure** (COMPLETED)
**Duration**: Week 1-2 | **Status**: ✅ **Complete** | **Build**: ESP32 ✅ ESP32-S3 ✅

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #22 | High | ✅ | Add LittleFS filesystem support to platformio.ini |
| #23 | High | ✅ | Create modular directory structure for effects framework |
| #24 | High | ✅ | Implement LumicoreFileSystem class with LittleFS backend |
| #25 | High | ✅ | Implement LumicoreConfigManager class for unified configuration |
| #26 | High | ✅ | Create LittleFS directory structure on device initialization |

**Key Deliverables**:
- ✅ Modular file structure (`include/storage/`, `src/storage/`, `include/effects/`)
- ✅ `LumicoreFileSystem` class with full LittleFS support
- ✅ `LumicoreConfigManager` for unified device configuration
- ✅ `EffectParameter` system foundation (sliders, toggles, dropdowns)
- ✅ JSON-based configuration persistence
- ✅ Main integration with config-driven setup

### 🚧 **Phase 2: Enhanced Parameter System** (NEXT UP)
**Duration**: Week 2-3 | **Status**: 🔜 **Ready to Start**

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #27 | High | 🔜 | Add Lua scripting engine integration |
| #28 | High | 🔜 | Create rich parameter validation system |
| #29 | High | 🔜 | Implement parameter UI generation |
| #30 | High | 🔜 | Add type-safe Lua parameter access functions |
| #31 | Medium | 🔜 | Create parameter metadata parsing |

**Planned Deliverables**:
- 🔜 Lua VM integration and lifecycle management
- 🔜 Enhanced parameter types with validation
- 🔜 Dynamic web UI generation based on parameter definitions
- 🔜 Type-safe Lua API for parameter access
- 🔜 Parameter schema validation and bounds checking

### 📋 **Phase 3: Palette System** (PLANNED)
**Duration**: Week 3-4 | **Status**: ⏳ **Planned**

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #32 | High | ⏳ | Study WLED palettes and implement user-friendly definitions |
| #33 | High | ⏳ | Support gradient, discrete, and named color palettes |
| #34 | High | ⏳ | Implement Lua palette API |
| #35 | Medium | ⏳ | Create palette selection as dropdown parameter |
| #36 | Medium | ⏳ | Add built-in palette library |

**Planned Deliverables**:
- ⏳ `PaletteManager` class with multiple palette formats
- ⏳ JSON-based palette definitions (gradient, discrete, named)
- ⏳ Lua palette API with color interpolation
- ⏳ Palette dropdown parameter integration
- ⏳ Built-in palette library (rainbow, fire, ocean, etc.)

### 🌐 **Phase 4: Effect Management & HTTP API** (PLANNED)
**Duration**: Week 4-5 | **Status**: ⏳ **Planned**

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #37 | High | ⏳ | Create effect registry with metadata parsing |
| #38 | High | ⏳ | Implement effect loading from filesystem |
| #39 | High | ⏳ | Build HTTP API endpoints for effect management |
| #40 | High | ⏳ | Add parameter validation and UI generation |
| #41 | Medium | ⏳ | Create effect preview/testing system |

**Planned Deliverables**:
- ⏳ `EffectRegistry` with metadata and discovery
- ⏳ Effect loading from `/effects/*.lua` files
- ⏳ HTTP API: `/api/v1/effects`, `/api/v1/effects/{name}/params`
- ⏳ Dynamic parameter UI generation
- ⏳ Effect parameter validation and bounds checking

### ⚡ **Phase 5: Lua Engine & Effects** (PLANNED)
**Duration**: Week 5-6 | **Status**: ⏳ **Planned**

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #42 | High | ⏳ | Integrate Lua scripting engine |
| #43 | High | ⏳ | Create LED control API bindings for Lua |
| #44 | High | ⏳ | Implement effect execution engine |
| #45 | High | ⏳ | Add built-in effect library |
| #46 | Medium | ⏳ | Create effect performance monitoring |

**Planned Deliverables**:
- ⏳ `LuaEffectsEngine` class for script execution
- ⏳ Lua API: `setPixel()`, `getPixel()`, `fillRange()`, `blend()`, etc.
- ⏳ Effect execution with frame timing control
- ⏳ Built-in effect library (port popular WLED effects)
- ⏳ Memory management and performance optimization

### 🚀 **Phase 6: Advanced Features** (PLANNED)
**Duration**: Week 6-7 | **Status**: ⏳ **Planned**

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #47 | Medium | ⏳ | 2D matrix support for grid-based effects |
| #48 | Medium | ⏳ | Effect transitions and blending between effects |
| #49 | Low | ⏳ | Playlist execution engine with scheduling |
| #50 | Low | ⏳ | WebSocket API for real-time parameter updates |
| #51 | Low | ⏳ | Sound-reactive effect framework |

**Planned Deliverables**:
- ⏳ 2D matrix coordinate mapping and effects
- ⏳ Effect transition system with smooth blending
- ⏳ `PlaylistManager` with scheduling and automation
- ⏳ WebSocket integration for real-time updates
- ⏳ Audio input processing for sound-reactive effects

### 🎯 **Phase 7: Effect Run Modes** (PLANNED)
**Duration**: Week 7-8 | **Status**: ⏳ **Planned**

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #52 | High | ⏳ | Implement `single` run mode - prevent overlapping effect execution |
| #53 | High | ⏳ | Implement `restart` run mode - stop current effect and start new one |
| #54 | High | ⏳ | Implement `queued` run mode - queue effects for sequential execution |
| #55 | Medium | ⏳ | Add run mode configuration to effect metadata |
| #56 | Medium | ⏳ | Create effect execution queue manager |
| #57 | Low | ⏳ | Add run mode limits and overflow handling |

**Planned Deliverables**:
- ⏳ `EffectRunModeManager` class for execution control
- ⏳ Effect queue system with FIFO ordering
- ⏳ Run mode configuration in effect metadata
- ⏳ API endpoints for run mode management
- ⏳ Warning system for mode violations (similar to Home Assistant)

**Run Mode Behaviors**:
- **`single`**: Default mode. Prevents multiple simultaneous executions, issues warning if attempted
- **`restart`**: Stops current effect immediately and starts new one
- **`queued`**: Adds new effect to queue, executes after current completes
- **Configuration**: Each mode supports `max` limits and `max_exceeded` warning behavior

### 🔧 **Phase 8: Modular Extensions System** (PLANNED)
**Duration**: Week 8-9 | **Status**: ⏳ **Planned**

| Task | Priority | Status | Description |
|------|----------|--------|-------------|
| #58 | High | ⏳ | Design module interface and lifecycle management |
| #59 | High | ⏳ | Create module registry and discovery system |
| #60 | High | ⏳ | Implement module loading from filesystem |
| #61 | Medium | ⏳ | Add module dependency resolution |
| #62 | Medium | ⏳ | Create module configuration and settings |
| #63 | Low | ⏳ | Add module hot-reload capabilities |

**Planned Deliverables**:
- ⏳ `ModuleManager` class for lifecycle management
- ⏳ Module interface with init/update/cleanup hooks
- ⏳ Module discovery from `/modules/*.lua` files
- ⏳ Dependency resolution and loading order
- ⏳ Module configuration through JSON metadata
- ⏳ Hot-reload system for development

**Module System Features**:
- **Interface**: Standardized module interface similar to WLED usermods
- **Discovery**: Automatic loading from `/modules/` directory
- **Lifecycle**: `init()`, `update()`, `cleanup()` hooks
- **Dependencies**: Module dependency resolution and ordering
- **Configuration**: Per-module settings and parameters
- **Integration**: Access to LED control, HTTP API, and effect system

---

## 📊 **Progress Summary**

### Overall Progress
- **Total Tasks**: 64 planned
- **Completed**: 26 tasks (41%)
- **In Progress**: 0 tasks
- **Next Up**: 6 tasks (Core Firmware + Phase 2)
- **Planned**: 32 tasks (Phases 3-8)

### Current Phase Status
- ✅ **Phase 0 (Core Firmware)**: 19/22 tasks complete (86%)
- ✅ **Phase 1 (Storage Foundation)**: 5/5 tasks complete (100%)
- 🔜 **Phase 2 (Parameter System)**: 0/5 tasks started
- ⏳ **Phase 3 (Palette System)**: Not started
- ⏳ **Phase 4 (Effect Management)**: Not started
- ⏳ **Phase 5 (Lua Engine)**: Not started
- ⏳ **Phase 6 (Advanced Features)**: Not started
- ⏳ **Phase 7 (Effect Run Modes)**: Not started
- ⏳ **Phase 8 (Modular Extensions)**: Not started

### Build Status
- **ESP32 Debug**: ✅ Compiles (88.2% flash, 14.8% RAM)
- **ESP32-S3 Debug**: ✅ Compiles (33.1% flash, 14.7% RAM)

---

## 🎯 **Next Actions**

### Immediate (This Week)
1. **Complete Core Firmware**: Implement Improv WiFi provisioning (#4)
2. **Start Phase 2**: Begin Lua engine integration (#27)
3. **Add Testing**: Create basic unit tests (#11)

### Short Term (Next 2 Weeks)
1. Complete Phase 2 (Enhanced Parameter System)
2. Begin Phase 3 (Palette System)
3. Establish effect file format and metadata standards

### Medium Term (Next Month)
1. Complete Phases 3-4 (Palette System + Effect Management)
2. Build comprehensive HTTP API
3. Create web-based effect editor

---

## 📝 **Notes**
- All phases build upon the solid foundation established in Phases 0-1
- LittleFS filesystem provides reliable storage for effects and configurations
- Modular architecture allows independent development of each component
- ESP-IDF logging system provides excellent debugging capabilities
- Both ESP32 and ESP32-S3 platforms fully supported

*Last Updated: 2025-01-05*