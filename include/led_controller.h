#pragma once

#include <Arduino.h>

#include <FastLED.h>
#include <NeoPixelBus.h>

#define MAX_LEDS 1000

struct LEDState {
    uint8_t brightness;
    uint8_t hue;
    bool rainbow_mode;
    bool updated;
};

class LumicoreLEDController {
   public:
    LumicoreLEDController();
    ~LumicoreLEDController();

    bool begin(uint16_t numLEDs, uint8_t pin);
    void process();

    // LED control
    void setBrightness(uint8_t brightness);
    void setRainbowMode(bool enabled);
    void setHue(uint8_t hue);

    // State access
    uint8_t getBrightness() const;
    bool getRainbowMode() const;
    uint8_t getHue() const;
    uint16_t getLEDCount() const;
    uint8_t getLEDPin() const;

    // Thread-safe state access
    bool getState(LEDState& state) const;
    void setState(const LEDState& state);

   private:
    uint16_t numLEDs;
    uint8_t ledPin;
    bool initialized;

    // FastLED array for effects processing
    CRGB* leds;

    // NeoPixelBus for hardware output
    NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod>* strip;

    // Current state
    LEDState currentState;

    // Synchronization
    SemaphoreHandle_t stateSemaphore;

    // Effects
    void processRainbowEffect();
    void updateLEDOutput();

    // Internal state management
    bool allocateLEDArray();
    void deallocateLEDArray();
};