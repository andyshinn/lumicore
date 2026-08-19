#include "led_controller.h"

LumicoreLEDController::LumicoreLEDController()
    : numLEDs(0),
      ledPin(0),
      initialized(false),
      leds(nullptr),
      strip(nullptr),
      stateSemaphore(nullptr) {
    // Initialize state
    currentState.brightness = 128;
    currentState.hue = 0;
    currentState.rainbow_mode = true;
    currentState.updated = false;
}

LumicoreLEDController::~LumicoreLEDController() {
    if (initialized) {
        deallocateLEDArray();

        if (stateSemaphore) {
            vSemaphoreDelete(stateSemaphore);
        }
    }
}

bool LumicoreLEDController::begin(uint16_t numLEDs, uint8_t pin) {
    if (numLEDs > MAX_LEDS) {
        Serial.println("Error: LED count exceeds maximum");
        return false;
    }

    this->numLEDs = numLEDs;
    this->ledPin = pin;

    // Create semaphore for thread-safe access
    stateSemaphore = xSemaphoreCreateMutex();
    if (!stateSemaphore) {
        Serial.println("Error: Failed to create LED state semaphore");
        return false;
    }

    // Allocate LED arrays
    if (!allocateLEDArray()) {
        return false;
    }

    // Initialize FastLED
    FastLED.addLeds<WS2812B, 2, GRB>(leds, numLEDs);
    FastLED.setBrightness(currentState.brightness);

    // Initialize NeoPixelBus
    strip = new NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod>(numLEDs, pin);
    if (!strip) {
        Serial.println("Error: Failed to create NeoPixelBus");
        deallocateLEDArray();
        return false;
    }

    strip->Begin();

    Serial.println("LED Controller initialized with " + String(numLEDs) + " LEDs on pin " +
                   String(pin));

    initialized = true;
    currentState.updated = true;

    return true;
}

void LumicoreLEDController::process() {
    if (!initialized) {
        return;
    }

    bool needsUpdate = false;

    if (xSemaphoreTake(stateSemaphore, pdMS_TO_TICKS(5))) {
        needsUpdate = currentState.updated;
        if (needsUpdate) {
            currentState.updated = false;
        }
        xSemaphoreGive(stateSemaphore);
    }

    if (needsUpdate) {
        updateLEDOutput();
    }

    // Process rainbow effect if enabled
    if (currentState.rainbow_mode) {
        processRainbowEffect();
    }
}

void LumicoreLEDController::setBrightness(uint8_t brightness) {
    if (!initialized)
        return;

    if (xSemaphoreTake(stateSemaphore, pdMS_TO_TICKS(100))) {
        currentState.brightness = brightness;
        currentState.updated = true;
        xSemaphoreGive(stateSemaphore);
    }
}

void LumicoreLEDController::setRainbowMode(bool enabled) {
    if (!initialized)
        return;

    if (xSemaphoreTake(stateSemaphore, pdMS_TO_TICKS(100))) {
        currentState.rainbow_mode = enabled;
        currentState.updated = true;
        xSemaphoreGive(stateSemaphore);
    }
}

void LumicoreLEDController::setHue(uint8_t hue) {
    if (!initialized)
        return;

    if (xSemaphoreTake(stateSemaphore, pdMS_TO_TICKS(100))) {
        currentState.hue = hue;
        currentState.updated = true;
        xSemaphoreGive(stateSemaphore);
    }
}

uint8_t LumicoreLEDController::getBrightness() const {
    return currentState.brightness;
}

bool LumicoreLEDController::getRainbowMode() const {
    return currentState.rainbow_mode;
}

uint8_t LumicoreLEDController::getHue() const {
    return currentState.hue;
}

uint16_t LumicoreLEDController::getLEDCount() const {
    return numLEDs;
}

uint8_t LumicoreLEDController::getLEDPin() const {
    return ledPin;
}

bool LumicoreLEDController::getState(LEDState& state) const {
    if (!initialized || !stateSemaphore) {
        return false;
    }

    if (xSemaphoreTake(stateSemaphore, pdMS_TO_TICKS(10))) {
        state = currentState;
        xSemaphoreGive(stateSemaphore);
        return true;
    }

    return false;
}

void LumicoreLEDController::setState(const LEDState& state) {
    if (!initialized || !stateSemaphore) {
        return;
    }

    if (xSemaphoreTake(stateSemaphore, pdMS_TO_TICKS(100))) {
        currentState = state;
        currentState.updated = true;
        xSemaphoreGive(stateSemaphore);
    }
}

void LumicoreLEDController::processRainbowEffect() {
    static uint8_t hue = 0;

    if (xSemaphoreTake(stateSemaphore, pdMS_TO_TICKS(1))) {
        // Use FastLED for rainbow effect
        fill_rainbow(leds, numLEDs, hue, 7);
        hue += 1;

        // Update via NeoPixelBus
        for (int i = 0; i < numLEDs; i++) {
            strip->SetPixelColor(i, RgbColor(leds[i].r, leds[i].g, leds[i].b));
        }
        strip->Show();

        xSemaphoreGive(stateSemaphore);
    }
}

void LumicoreLEDController::updateLEDOutput() {
    if (!initialized || !strip) {
        return;
    }

    FastLED.setBrightness(currentState.brightness);

    // Copy FastLED data to NeoPixelBus
    for (int i = 0; i < numLEDs; i++) {
        strip->SetPixelColor(i, RgbColor(leds[i].r, leds[i].g, leds[i].b));
    }

    strip->Show();
}

bool LumicoreLEDController::allocateLEDArray() {
    leds = new CRGB[numLEDs];
    if (!leds) {
        Serial.println("Error: Failed to allocate LED array");
        return false;
    }

    // Initialize LEDs to black
    for (int i = 0; i < numLEDs; i++) {
        leds[i] = CRGB::Black;
    }

    return true;
}

void LumicoreLEDController::deallocateLEDArray() {
    if (leds) {
        delete[] leds;
        leds = nullptr;
    }

    if (strip) {
        delete strip;
        strip = nullptr;
    }
}