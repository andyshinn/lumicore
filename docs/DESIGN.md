# Lumicore — Design

**First written:** 2026-08-19 (as an effect-engine spec) · **Revised:** 2026-12-23
**Status:** Design agreed. The firmware is moving from PlatformIO/Arduino to plain ESP-IDF, which
covers M0 to M2 (§7). That code exists and runs on a classic ESP32; §7.1 lists what is still open.
Nothing after M2 is started.
**Goal:** LED firmware for dual-core ESP32 boards where every effect is a Lua script, driven
through a typed, self-describing HTTP API.

Claims in this document are labelled by where they come from:

- **(Aug)** — measured or verified during the August 2026 design work, not re-checked since.
- **(Dec)** — checked on 2026-12-23.
- **(unverified)** — an assumption or calculation that a milestone must confirm.

---

## 1. Decisions

| # | Decision | Rationale |
|---|---|---|
| D1 | **Targets: ESP32-S3 and classic ESP32.** Single-core parts (S2/C3/C6/H2) are out of scope. PSRAM is never required. | Dual-core is a design goal: rendering on core 1 is not interrupted by network work on core 0. Classic ESP32 is what most existing WLED controllers use. |
| D2 | **Platform: plain ESP-IDF 6.1, built with `idf.py`.** No PlatformIO and no Arduino core, not even as a component. | (Dec) Gives direct control of drivers, `sdkconfig` and OTA rollback, and a per-chip dependency lock file. A trial with similar features came out at 930 KB against 1,095 KB for the Arduino build on classic ESP32; it lacked the portal pages and Improv. ESPAsyncWebServer does not support Arduino 4.0 and NeoPixelBus needs an RMT driver that IDF 6.1 removed, so the old library set had to change either way. |
| D3 | **No execute-from-PSRAM.** Flash-write stalls are handled by debouncing writes and synchronising them with the frame boundary (§5.4), and the stall is measured. | XIP only exists on S3 boards with octal PSRAM, so it cannot be the answer once classic ESP32 is a target. Dropping it also drops `custom_sdkconfig` and the full ESP-IDF rebuild. |
| D4 | **LED output: FastLED's Channels API**, pinned by SHA, for clockless and APA102. It is private to the `lc_light` component. | (Dec) FastLED 3.10.10 compiles on IDF 6.1 without Arduino. `ChannelConfig` takes the pin, chipset timing, colour order and RGBW mode at runtime, which removes the reason it was rejected before. It replaces `hpwit/I2SClocklessLedDriver` and a separate `spi_master` backend. Measured in §4.4. APA102 on ESP32-S3 is rejected until M8: FastLED 3.10.10 reconfigures the panel driver inside an interrupt there, and also drives GPIO0 and GPIO21. |
| D5 | **FastLED for colour math too.** `addLeds<PIN>` is not used, because its pin is fixed at compile time. | One library for effects and output. MIT. |
| D6 | **Every effect is a Lua 5.4 script**, built-in or user-supplied, run once per frame and calling native C++ primitives. There is no native effect interface. | One authoring path and one parameter-declaration path. Hot loops (fill, blur, fade, palette lookup, noise) stay in C++. |
| D7 | **Permissive licence.** Effect algorithms may be ported from **WLED ≤ v0.14.4 (MIT)** and FastLED's MIT examples. | (Aug) WLED `v0.14.4/LICENSE` and `wled00/FX.cpp` are MIT; `v0.15.0` relicensed to EUPL v1.2 and is off-limits for copying. MIT requires preserving copyright notices (§8). |
| D8 | **Own named JSON HTTP API plus a WebSocket state push.** Not WLED's positional short keys. | Self-describing schema endpoint. Costs WLED's free Home Assistant integration. |
| D9 | **Parameter model: descriptor/value split** (§3). `kMaxSlots = 24`, `kMaxSegments = 8`. | Descriptors are declared by the script; values are a fixed-size array the render task reads without locks. Both limits are single constants. |
| D10 | **A device token guards write endpoints**: script upload, device config, OTA. Reads and effect control are open. | Script upload is code execution. Without TLS this stops casual access, not a sniffer on the LAN. |
| D11 | **Frame rate is a setting, not a promise.** The device reports achieved FPS, render time and wire time. | The wire limit (§4.1) and script cost both vary by install. |
| D12 | **WiFi setup: Flexifi, ported to an ESP-IDF component in its own repository**, plus Improv over serial. | Keeps the portal reusable. The app owns one `esp_http_server`; the portal adds its routes while active and removes them when it stops, so there is no port-80 handoff. |

### 1.1 In the first release

WS2812-class RGB, SK6812 RGBW, APA102, multiple lanes, segments, presets, script upload,
WebSocket state push, token auth, OTA on boards with 8 MB flash or more.

### 1.2 Deferred

MQTT, DDP / E1.31 / Art-Net realtime input, HTTPS, role-based access, rate limiting, sound
reactivity, 2D matrix, playlists, effect transitions, any UI client, and the **notification
overlay** (its slot in the pipeline is reserved now, §5.3).

The old roadmap's Phase 7 (run modes) and Phase 8 (module system) stay cut. Scripts on LittleFS
are the extension mechanism.

### 1.3 Changed since August

| August | Now | Why |
|---|---|---|
| S3 only, N8R8/N16R8 required | S3 and classic ESP32, no PSRAM requirement | Run on existing WLED controllers |
| pioarduino + `CONFIG_SPIRAM_XIP_FROM_PSRAM` | Plain ESP-IDF 6.1 with `idf.py`, no XIP | Control and maintainability (D2); XIP is S3-only |
| `hpwit/I2SClocklessLedDriver` | FastLED Channels API | Runtime pins arrived in FastLED (D4) |
| Native C++ effects; Lua a late spike | Lua is the only effect language | Lua is the product |
| `constexpr` descriptors in flash | Descriptors declared by the script, cached on LittleFS | Follows from the above |
| One lane, WS2812, HTTP only, no auth | Lanes, RGBW, APA102, WebSocket, token | First-release scope |
| "≥ 42 FPS at ≤ 300 LEDs" | Configurable, reported | The old target did not match its own table |
| Two-buffer RCU | Versioned snapshot with a per-frame copy | The two-buffer scheme could tear (§3.5) |

---

## 2. Current state

The Arduino firmware is the "initial checkpoint" commit (`7381f70`): a captive portal, WiFi, mDNS,
three HTTP routes and a hardcoded rainbow. The ESP-IDF port replaces it, and the defects below are
what the port must not carry over. File names refer to that commit.

### 2.1 Defects to fix

| # | Defect | Location |
|---|---|---|
| B1 | **Brightness is an end-to-end no-op.** `FastLED.setBrightness` only applies inside `FastLED.show()`, which is never called; the blit copies `leds[i]` unscaled into NeoPixelBus. | `src/led_controller.cpp:198`, `:201-203` |
| B2 | **A clean clone does not compile.** `#define DEVICE_NAME` collides with Improv 1.2.6's `enum Command { … DEVICE_NAME … }`. Builds locally only because `.pio/libdeps` caches 1.2.5. | `include/config.h:9` |
| B3 | **Local absolute-path dependency** on `file:///Users/andy/GitHub/andyshinn/flexifi`. | `platformio.ini:20` |
| B4 | **WiFi credentials never load**, so the captive portal runs on every boot. `Flexifi::init()` is never called. | `src/wifi_manager.cpp:70` |
| B5 | **Improv stub hijacks WiFi.** `handleWifiSettings()` ignores its argument and calls `WiFi.begin("TestNetwork","TestPassword")`. | `src/main.cpp:83`, `src/improv_service.cpp:163-177` |
| B6 | **`EffectParameter` has a double-free and a dangling return.** Zero callers; delete the file. | `src/effects/parameter_types.{h,cpp}` |
| B7 | **Mutex held across the blocking strip transmit**, taken with a 1-tick timeout so frames drop under HTTP load; three unsynchronised cross-core reads of `currentState`. | `src/led_controller.cpp:178-189`, `:91`, `:129-139` |
| B8 | **Release builds emit no serial output**, including the IP banner. | `platformio.ini:39`, `:53` |
| B9 | **`ElegantOTA` is AGPL-3.0**, included and unused. | `platformio.ini:23` |
| B10 | **A bad config value bricks the device.** `led_count > MAX_LEDS` makes `begin()` fail, which `main.cpp` answers with `ESP.restart()`. Clamp instead. | `src/led_controller.cpp:28-31`, `src/main.cpp:68-71` |
| B11 | **Everything compiles at `-std=gnu++11`.** Resolved by IDF 6.1, which defaults to a current C++ standard. | `platformio.ini` |
| B12 | **The AP password is the compile-time constant `lumicore123`.** Derive it per device or leave the setup AP open and short-lived. | `include/config.h:31` |

### 2.2 Dead code, not ported

`src/effects/parameter_types.cpp`, `LumicoreConfigManager`'s six current-effect accessors,
`LumicoreLEDController::getState/setState`, `validateLEDRequest()`, `handleNotFound()`,
`LumicoreHTTPServer::process()`, and the config constants `WIFI_TASK_PRIORITY`, `DEBUG_LED_FPS`,
`LED_FPS_REPORT_INTERVAL_MS`, `HEAP_REPORT_INTERVAL_MS`, `LED_EFFECT_TIMEOUT_MS`.

---

## 3. Parameter model

### 3.1 The core idea

WLED conflates the **descriptor** (what a parameter is: name, type, range, default) with the
**value** (what it is set to right now). That produces its 8-slot budget and hand-replicated field
lists. Lumicore keeps them apart, so serialise, deserialise, clamp, diff, apply-defaults and
emit-schema are each one loop over `ParamDesc[]`.

| | Descriptor | Value | Effect state |
|---|---|---|---|
| Type | `ParamDesc` (POD) | `PV` (4-byte union) | Lua table per effect instance |
| Source | the script's manifest | API writes | the script |
| Where | descriptor arena, active effects only | `PV v[24]` per segment in the snapshot | Lua pool |
| Writer | core 0, at effect load | core 0 | core 1 |
| Reader | core 0 | core 1, from its private copy | core 1 |

### 3.2 Types

`Int  Float  Bool  Enum  Color  Palette  Duration  Trigger  Vec2  Curve`

`Color` carries a white channel (§4.4).

### 3.3 Descriptor

`ParamDesc` carries: stable `key` (wire identity, never changes, never reused), `label`, `unit`,
`group`, `opts`, hard `lo`/`hi`/`def`/`step`, soft `uiLo`/`uiHi`, `identity` (the value at which the
parameter is a visual no-op), `dep` (one visibility condition), `flags`, numeric `slot`, `type`,
`scale` (UI response curve only), `widget`, `decimals`, `arity`.

It stays trivially copyable and trivially destructible, pinned by `static_assert`. Strings are
pointers into the effect's descriptor arena. `sizeof(PV) == 4` and `PV`'s default constructor is
`= default`, so snapshots are zero-initialised statically.

### 3.4 Authoring

A script declares itself with one manifest call and defines `render`:

```lua
effect {
  name = "Fire", version = 1,
  attribution = "Fire2012 — Mark Kriegsman (MIT)",
  params = {
    int    { "cooling",  0, 255, 55,  unit = "%", group = "Flame" },
    int    { "sparking", 0, 255, 120, group = "Flame", sentinels = { [0] = "Off" } },
    palette{ "palette",  "heat", group = "Colour" },
    bool   { "reverse",  false },
  },
}

function init(ctx)  heat = bytes(ctx.length)  end

function render(ctx, p)
  cool(heat, p.cooling)          -- native primitives do the per-pixel work
  ignite(heat, p.sparking)
  ctx:map(heat, p.palette, p.reverse)
end
```

Adding a parameter edits that table and nothing else.

Slots are assigned in declaration order at load. Persistence and the wire format are keyed by
`key`, so reordering a manifest is harmless. `aliases = { "cool" }` on a parameter keeps old
presets loading after a rename.

### 3.5 Cross-core

All mutations funnel through one writer path on core 0, guarded by a core-0 mutex so a later
second writer (MQTT) is safe. The writer edits a staging snapshot and publishes it by copying into
the shared snapshot under a sequence counter. The render task, once per frame and only if the
counter changed, copies the shared snapshot (about 1.7 KB, (Aug)) into its private copy, retrying
on a torn read and keeping the previous frame's values after a bounded number of retries.

**The render task never takes a mutex and never reads memory the writer can touch mid-frame.** The
August two-buffer scheme did not have the second property: two writes inside one frame put the
second write into the buffer being rendered.

Parameter values are pushed into the script's `p` table only when the counter changes, so there is
no name lookup per frame.

Telemetry written by scripts (read-only parameters) lives outside the snapshot, so a script cannot
overwrite the user's values.

**Structural edits** (effect switch, segment layout, script reload) go through a small command
queue drained by the render task at a frame boundary, because the Lua state is only ever touched on
core 1. Core 0 reads the script file into RAM first; the render task never reads flash. Compiling a
script costs one or more late frames (unverified, measure at M3).

### 3.6 Forward compatibility

A preset saved under one script version loads under the next: known keys resolve, missing keys
take the descriptor default, unknown keys are kept in `extras` and survive a re-save. Effect state
is never persisted; `init()` runs again on load.

### 3.7 Manifest cache

The script is the source of truth. When a script is installed (at upload, or at first boot of a
firmware build for built-ins), its manifest is extracted once in a throwaway sandbox, validated,
and written as a sidecar on LittleFS keyed by the script's hash. `GET /api/v1/effects` streams
from sidecars. Only effects assigned to a segment have descriptors in RAM.

### 3.8 Rejected

- **Normalised 0..1 parameter values.** Store real units; put the feel in `scale`, applied by the
  UI and never by the engine.
- **On-device JSON Schema validation.** Emit JSON-Schema-shaped keys so `ajv` works off-device;
  validate on-device with a switch-and-clamp; check the emitted schema against a meta-schema in CI.
- **A mutex or FreeRTOS queue for parameter values.** Queues are for structural commands only.
- **WLED wire compatibility**, and the August "WLED-compat shim": porting a WLED effect now means
  rewriting it in Lua, so there is no C++ call site to shim.
- **A reserved per-pixel parameter accessor** (`fAt`). In Lua a spatial read can be added later as
  a new call without touching existing scripts.

---

## 4. Platform and hardware

### 4.1 Wire limit

WS2812 is 800 kbps, 24 bits per LED: **30 µs per LED**, plus a 300 µs latch. RGBW is 40 µs.

| LEDs on one lane | RGB frame time | max FPS |
|---|---|---|
| 100 | 3.30 ms | 303 |
| 300 | 9.30 ms | 108 |
| 545 | 16.65 ms | 60 |
| 783 | 23.79 ms | 42 |
| 1000 | 30.30 ms | 33 |

Parallel lanes multiply lines; they never speed up a line. The configured frame rate is a ceiling;
the frame period is `max(1/fps, render + wire)` while `show()` blocks.

### 4.2 Targets and partitions

| Board class | Flash | OTA | Notes |
|---|---|---|---|
| Classic ESP32, 4 MB | single app partition + LittleFS | **no** | Full features otherwise. Sizes fixed at M0 from the measured binary. |
| Classic ESP32, ≥ 8 MB | two app slots + LittleFS | yes | |
| ESP32-S3, ≥ 8 MB | two app slots + LittleFS | yes | PSRAM used for the Lua pool if present. |

(Aug) Lua 5.4 trimmed to base/math/string/table measured +107,616 bytes.

### 4.3 Task placement

Set in `sdkconfig.defaults` and in the server config:

- lwIP and `esp_timer` are pinned to core 0. WiFi and the default event loop already run there.
- `esp_http_server` runs with `core_id = 0`.
- The RMT interrupt is installed from the render task, so it runs on core 1, and
  `CONFIG_RMT_TX_ISR_CACHE_SAFE` keeps it serviced while the flash cache is off. FastLED may choose
  a different peripheral; M1 records which one is used on each chip.

The render task uses `xTaskDelayUntil`, subscribes to the task watchdog, and reports per-frame
render time, wire time and maximum lateness.

### 4.4 Output

- **Lanes.** A lane is one data pin (clockless) or a data/clock pair (APA102) with a pixel type,
  colour order and length. Lanes concatenate, in configured order, into one logical pixel index
  space. Changing lanes takes effect after a reboot in the first release.
- **Segments.** Up to 8 non-overlapping ranges of the logical space. A segment may span lanes.
  Each owns its effect, parameter values and a persistent pixel buffer (trail effects read the
  previous frame back).
- **RGBW.** Segment buffers are `CRGB[]`, so FastLED's array functions apply directly. A segment
  that touches an RGBW lane also gets a one-byte-per-pixel white plane. White comes from the
  script when it writes it, otherwise from the lane's white mode (`none` or `auto`, which moves
  the common part of R, G and B into W).
- **Per-lane settings.** Each FastLED channel has its own colour order and RGBW mode. Mixed
  orders across parallel lanes are (unverified) until M8.
- **Measured on classic ESP32 (Dec), without WiFi.** WS2812 and RGBW use FastLED's RMT driver, APA102 its
  I2S driver.

  | LEDs | Heap used | Max FPS | Wire time |
  |---|---|---|---|
  | 100 WS2812 | 11.2 KB | 231 | 3.5 ms |
  | 300 WS2812 | 13.2 KB | 91 | 9.5 ms |
  | 1000 WS2812 | 20.1 KB | 29 | 30.5 ms |
  | 300 RGBW | 14.0 KB | 74 | 11.8 ms |
  | 300 APA102 | 34.2 KB | 143 | 5.5 ms |
  | 1000 APA102 | 92.7 KB | 50 | 16.0 ms |

  With WiFi connected and constant HTTP requests, 100 WS2812 LEDs held 60 FPS. APA102 allocates memory
  in every frame, which breaks rule 1 in §5.1; M8 replaces that path. ESP32-S3 has not been measured.
- **FastLED workarounds**, in `lc_light`: its RMT interrupt code is forced into RAM, and
  `frame_driver.hpp` replaces its end-of-frame wait. Recheck both when updating FastLED.
- **A failed driver** stops output until a reboot. The rest of the device keeps running.
- **Output stage order:** compose segments → sum current and compute power-limit scale →
  brightness × limit × gamma → colour order → driver. The power limit is two passes; it cannot be
  computed inside the blit it scales.

### 4.5 Pins

Config validation **rejects** pins that cannot work. Classic: 6–11 (flash), 34–39 (input only) and
numbers that do not exist. S3: 19/20 (USB), 22–25 (do not exist) and 26–32 (flash).

Pins that ESP-IDF reserved for flash or PSRAM at startup are rejected as well.

It **warns** about strapping pins but accepts them, because shipping controllers use them: the
QuinLED Dig-Quad v4 has LED1 on GPIO2, LED2 on GPIO4 and LED3 on GPIO12. Classic: 0, 2, 5, 12, 15.
S3: 0, 3, 45, 46. On classic ESP32 a pull-up on GPIO2 can present as "the board stopped accepting
uploads".

The defaults are Kconfig options: GPIO2 on classic ESP32, GPIO4 on S3.

---

## 5. Architecture

```
core 0 (protocol)                         core 1 (application)
─────────────────                         ────────────────────
WiFi 23 / esp_timer 22 / lwIP 18          render task (highest priority on core 1)
event loop 20, esp_http_server 5 (§4.3)     │  xTaskDelayUntil
  │                                         │
  ├─ HTTP / WebSocket handlers              ├─ drain structural command queue
  │     │ values      │ structural          ├─ copy snapshot if its counter changed
  │     ▼             ▼                     ├─ for each segment: script render(ctx, p)
  │  shared snapshot  command queue ───────►├─ [overlay slot — reserved]
  │  (seq counter) ────────────────────────►├─ power limit, brightness, gamma
  │                                         ├─ Output::show()  (clockless | SPI)
  ├─ flash flusher (debounced) ◄── gate ───►├─ Lua GC step
  └─ LittleFS / NVS                         └─ publish telemetry
```

### 5.0 Components

Each part is an ESP-IDF component with one public header. `main` is the only place that connects
them, through callbacks, so each builds and can be tested without the others.

| Component | Owns | Header |
|---|---|---|
| `lc_core` | Shared value types and Kconfig options | `types.hpp` |
| `lc_storage` | NVS, LittleFS, saved config and state, the flash flusher | `config_store.hpp` |
| `lc_light` | Render task, effects, FastLED | `light.hpp` |
| `lc_http` | `/api/v1` routes | `http_api.hpp` |
| `lc_net` | WiFi through Flexifi, Improv, mDNS | `net.hpp` |
| `flexifi` | Setup portal and saved networks (separate repository) | `flexifi.hpp` |

### 5.1 Rules

1. The render task never takes a mutex, never touches flash, and never allocates from the system
   heap. Lua allocates only from its own pool.
2. Flash writes never happen inside a request handler. Mark dirty, coalesce, flush from a
   low-priority core-0 task after 2–5 s idle, through the gate in §5.4.
3. Scripts never call `show()` and keep state only in their own instance. The renderer owns the
   outputs.
4. Scripts address pixels through `ctx` (length and drawing calls), never a global index or the
   output buffer.
5. Scripts take time from `ctx.t` and `ctx.dt`, never a clock call, so the same script is
   deterministic in host tests.

### 5.2 Lua runtime

- **Lua 5.4 vendored in `components/lua/`.** (Aug) Patch `luaconf.h` to `#define LUA_32BITS 1` in-tree,
  because its unconditional `0` overrides `-DLUA_32BITS`. Wrap headers in `extern "C"`. Never call
  `luaL_openlibs` (+41 KB); register base, math, string and table only.
- **One Lua state**, owned by the render task. Each effect instance runs in its own environment
  table, so scripts cannot see each other's globals.
- **Sandbox.** No `io`, `os`, `require`, `dofile`, `loadfile` or `debug`. `load` accepts text
  only: precompiled bytecode from a user is not verified by Lua and is rejected.
- **Memory.** A dedicated pool allocated once at boot and managed with ESP-IDF's `multi_heap`, so
  the VM never contends for the system heap lock and cannot fragment the system heap. Exhaustion
  is a script error, not a device fault. Pool size is a build constant set from M3 measurements.
- **Time.** A count hook aborts a `render` that exceeds its instruction budget.
- **GC.** Stopped at init; one bounded step per frame after the frame is handed to the driver.
- **Failure.** A script that errors, runs out of memory or exceeds its budget is stopped, its
  segment goes dark, and the error with line number is exposed on the segment and pushed over
  WebSocket. A script that fails at boot is not retried, so a bad script cannot boot-loop the device.
- **Pixels stay native.** (Aug) A 300-pixel framebuffer as a Lua table measured 17,465 bytes.
  Scripts hold handles to native buffers.
- **Built-ins** are embedded in the firmware image as source and cannot be modified or deleted
  over the API. User scripts live on LittleFS.
- (Aug) Lua over Berry: Berry's GC is stop-the-world with no step API and benchmarked 4–4.5× slower.

The primitive library is the performance design. A script that loops over pixels in Lua is allowed
and will be slow; the answer to a slow effect is a new primitive, not a native effect.

### 5.3 Overlay slot (reserved)

A notification is an effect instance with a finite lifetime drawn over a segment's base effect.
It is not implemented in the first release, but three things are fixed now so it stays additive:

- Scripts draw to the target `ctx` gives them, which is not assumed to be the segment's buffer.
- The compositor has a stage between the base render and the output stage.
- An effect instance has a lifetime field; base effects use "forever".

### 5.4 Flash-write gate

Every LittleFS or NVS write disables the flash cache on both cores and masks non-IRAM interrupts
for its duration. The flusher therefore asks the render task for a gap: the render task finishes
the frame in flight, holds the next one, signals, and resumes when the write returns. A save costs
held frames, not corrupted ones. On classic ESP32
(Dec) the worst write stalls 40 to 46 ms and does not corrupt the output with or without the gate; the
gate only decides where the pause falls. ESP32-S3 is not measured. Flexifi's own NVS writes, when a
network is saved or forgotten, do not go through the gate.

Storage is formatted only when it holds no LittleFS superblock. If it does but cannot be mounted, the
device runs on defaults and cannot save until the partition is erased (§9).

---

## 6. API

All under `/api/v1`. **T** marks endpoints that require `Authorization: Bearer <token>`.

| Endpoint | Purpose |
|---|---|
| `GET /info` | Version, chip, heap, lanes, achieved FPS, render and wire time |
| `GET`, `PATCH /state` | Power, global brightness, target FPS |
| `GET /config`, `PUT /config` **T** | Device name, lanes, pixel types, current limit |
| `GET /effects`, `GET /effects/{slug}` | Catalogue and typed schema |
| `PUT /effects/{slug}` **T**, `DELETE /effects/{slug}` **T** | Upload or remove a user script |
| `GET`, `PUT /segments` | Segment layout |
| `GET`, `PATCH /segments/{n}` | Effect selection and parameter values |
| `GET /presets`, `PUT`/`DELETE /presets/{name}`, `POST /presets/{name}/apply` | Named snapshots of segments and values |
| `POST /ota` **T** | Firmware upload, boards with two app slots only |
| `/ws` | Server push: state, segment changes, script errors, telemetry at a capped rate |

- The token is generated at first boot, stored in NVS, and shown on serial and in the provisioning
  portal.
- CORS headers are sent on every response so a browser client on another origin can be added later.
  Because reads and light control need no token, any web page opened on the same network may be able
  to read `/info` and change the light. Accepted for now; config, scripts and OTA will need the token.
- Errors are JSON with a stable `code` and the offending `key`.

---

## 7. Milestones

Each ends in something observable on hardware or over HTTP, on **both** chips unless stated.

| # | Name | Work | Observable |
|---|---|---|---|
| M0 | Builds anywhere | ESP-IDF 6.1 project for classic 4 MB and S3. PlatformIO, Arduino, ElegantOTA and NeoPixelBus removed. Components and stubs (§5.0). Partition tables. Storage and HTTP API. Fix B2, B3, B8, B10, B11, B12. `LICENSE`. CI. | A fresh clone builds with `idf.py`. Serial prints the version and IP. |
| M1 | Real output | FastLED channel output, one lane, RGB and RGBW. One `renderFrame()`. Brightness and gamma (B1, B7). Frame timing counters. Flash-write gate. | `curl` a brightness change and the strip dims. Stall and driver-mode numbers recorded. |
| M2 | Survives a power cycle | Flexifi on ESP-IDF. Fix B4: saved networks before the portal, reconnect with backoff. Working Improv over serial (B5). mDNS. | Provision once, power-cycle, rejoins without a phone. |
| M3 | Lua draws a frame | Vendored Lua, sandbox, memory pool, budget hook, first primitives, Fire as an embedded script. | Fire runs. Recorded: binary size delta, pool high-water mark, µs per frame at 100 and 300 LEDs. |
| M4 | Typed control | Manifest parsing, `ParamDesc`, snapshot with sequence counter, command queue. `/effects`, `/segments/0`, `/state`. Token and CORS. Delete `parameter_types` (B6). | `PATCH {"cooling":30}` changes the flames. Schema endpoint validates against the meta-schema in CI. |
| M5 | Three effects | Palettes, persistent segment buffers, more primitives, two more built-ins. | Three distinct effects switched with one `curl`. |
| M6 | User scripts | Upload, manifest cache, error reporting, delete. | Upload a script and select it. A broken script reports its error and the device stays up. |
| M7 | Persistence | Debounced state save and restore, presets, two-pass power limit. | Settings survive a reboot. 300 LEDs at full white on a 2 A supply stay up, dimmed. |
| M8 | Lanes and segments | Multiple clockless lanes, APA102 backend, segment layout API. | Two lanes of different lengths show two effects in three segments. |
| M9 | Live state | `/ws` push. | A second client sees a change within one push interval. |
| M10 | OTA | `esp_ota_ops` upload with rollback, token required. | Update a ≥ 8 MB board over HTTP; a bad image rolls back. |
| MT | Host tests *(started in M0)* | `test/host`: a plain CMake build of the code that does not touch ESP-IDF, starting with config validation. Primitives, parameter code and Lua golden-frame tests join after M3. | Host tests green in CI. |

### 7.1 Open after the ESP-IDF port

- Nobody has looked at a real strip yet. The signal was checked by capturing the pin.
- ESP32-S3 builds but has not run on hardware.
- The setup page has not been opened from a phone.
- Gamma (M1), `LICENSE` and a CI run (M0).
- S3 boards with only native USB cannot use Improv, which listens on UART0.

M3 is the risk milestone. Nothing after it is planned in detail until its three numbers exist on a
4 MB classic ESP32 without PSRAM, the tightest target.

---

## 8. Attribution

Every script ported from another project carries its origin and licence in the manifest's
`attribution` field, which the API surfaces, and in a header comment:

```lua
-- Fire 2012 — Mark Kriegsman (FastLED Fire2012, MIT);
-- adapted from WLED v0.14.4 (MIT), Harm Aldick / Christian Schwinne.
```

---

## 9. Open items

- **Licence text.** D7 says permissive; the repository has no `LICENSE`. MIT is assumed.
- **Flexifi's ESP-IDF branch** must be pushed and pinned by SHA. Until then builds find it through
  the `FLEXIFI_PATH` environment variable, so M0's "fresh clone builds" is not met.
- **OTA on 4 MB boards.** The smaller IDF image may leave room for two app slots. Decide after M3,
  when the size with Lua is known; the partition table cannot be changed over the air.
- **Factory reset.** Needed to recover from a corrupted file system without a cable.
- **Client.** No UI is planned. The schema keeps its UI fields so one can be added.
- **Classic ESP32 memory budget.** WiFi, the Lua pool, segment buffers and FastLED buffers share
  internal RAM. M1 and M3 produce the numbers that set `kMaxPixels` and the pool size.
- **Mixed colour order across lanes** (§4.4).

## 10. Other documents

- `docs/RESEARCH.md` and `docs/DEVELOPMENT_ROADMAP.md` are superseded by this file and kept for
  history.
- The `tzapu/WiFiManager` guides were removed: neither this firmware nor Flexifi uses it.
