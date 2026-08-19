#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <vector>

enum class ParameterType { SLIDER, TOGGLE, DROPDOWN };

struct SliderParameter {
    int min;
    int max;
    int defaultValue;
    int currentValue;

    SliderParameter(int minVal = 0, int maxVal = 255, int defVal = 128)
        : min(minVal),
          max(maxVal),
          defaultValue(defVal),
          currentValue(defVal) {}
};

struct ToggleParameter {
    bool defaultValue;
    bool currentValue;

    ToggleParameter(bool defVal = false) : defaultValue(defVal), currentValue(defVal) {}
};

struct DropdownParameter {
    std::vector<String> options;
    String defaultValue;
    String currentValue;

    DropdownParameter(const std::vector<String>& opts = {}, const String& defVal = "")
        : options(opts),
          defaultValue(defVal),
          currentValue(defVal) {}
};

class EffectParameter {
   public:
    EffectParameter(const String& paramName, const String& desc = "");
    ~EffectParameter();

    // Factory methods
    static EffectParameter createSlider(const String& name,
                                        int min,
                                        int max,
                                        int defaultVal,
                                        const String& description = "");
    static EffectParameter createToggle(const String& name,
                                        bool defaultVal,
                                        const String& description = "");
    static EffectParameter createDropdown(const String& name,
                                          const std::vector<String>& options,
                                          const String& defaultVal,
                                          const String& description = "");

    // Getters
    String getName() const {
        return name;
    }
    String getDescription() const {
        return description;
    }
    ParameterType getType() const {
        return type;
    }

    // Type-specific getters
    SliderParameter* getSliderData();
    ToggleParameter* getToggleData();
    DropdownParameter* getDropdownData();

    // Value operations
    bool setValue(const JsonVariant& value);
    String getValueAsString() const;
    JsonObject toJson() const;
    bool fromJson(const JsonObject& json);

   private:
    String name;
    String description;
    ParameterType type;

    union {
        SliderParameter* slider;
        ToggleParameter* toggle;
        DropdownParameter* dropdown;
    } data;

    void cleanup();
};