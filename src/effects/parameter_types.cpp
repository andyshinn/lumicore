#include "effects/parameter_types.h"

EffectParameter::EffectParameter(const String& paramName, const String& desc)
    : name(paramName),
      description(desc),
      type(ParameterType::SLIDER) {
    data.slider = nullptr;
}

EffectParameter::~EffectParameter() {
    cleanup();
}

EffectParameter EffectParameter::createSlider(const String& name,
                                              int min,
                                              int max,
                                              int defaultVal,
                                              const String& description) {
    EffectParameter param(name, description);
    param.type = ParameterType::SLIDER;
    param.data.slider = new SliderParameter(min, max, defaultVal);
    return param;
}

EffectParameter EffectParameter::createToggle(const String& name,
                                              bool defaultVal,
                                              const String& description) {
    EffectParameter param(name, description);
    param.type = ParameterType::TOGGLE;
    param.data.toggle = new ToggleParameter(defaultVal);
    return param;
}

EffectParameter EffectParameter::createDropdown(const String& name,
                                                const std::vector<String>& options,
                                                const String& defaultVal,
                                                const String& description) {
    EffectParameter param(name, description);
    param.type = ParameterType::DROPDOWN;
    param.data.dropdown = new DropdownParameter(options, defaultVal);
    return param;
}

SliderParameter* EffectParameter::getSliderData() {
    return (type == ParameterType::SLIDER) ? data.slider : nullptr;
}

ToggleParameter* EffectParameter::getToggleData() {
    return (type == ParameterType::TOGGLE) ? data.toggle : nullptr;
}

DropdownParameter* EffectParameter::getDropdownData() {
    return (type == ParameterType::DROPDOWN) ? data.dropdown : nullptr;
}

bool EffectParameter::setValue(const JsonVariant& value) {
    switch (type) {
        case ParameterType::SLIDER: {
            if (!value.is<int>())
                return false;
            int val = value.as<int>();
            SliderParameter* slider = getSliderData();
            if (slider && val >= slider->min && val <= slider->max) {
                slider->currentValue = val;
                return true;
            }
            return false;
        }

        case ParameterType::TOGGLE: {
            if (!value.is<bool>())
                return false;
            ToggleParameter* toggle = getToggleData();
            if (toggle) {
                toggle->currentValue = value.as<bool>();
                return true;
            }
            return false;
        }

        case ParameterType::DROPDOWN: {
            if (!value.is<String>())
                return false;
            String val = value.as<String>();
            DropdownParameter* dropdown = getDropdownData();
            if (dropdown) {
                // Check if value is in options
                for (const String& option : dropdown->options) {
                    if (option == val) {
                        dropdown->currentValue = val;
                        return true;
                    }
                }
            }
            return false;
        }
    }
    return false;
}

String EffectParameter::getValueAsString() const {
    switch (type) {
        case ParameterType::SLIDER:
            return String(data.slider ? data.slider->currentValue : 0);
        case ParameterType::TOGGLE:
            return String(data.toggle ? data.toggle->currentValue : false);
        case ParameterType::DROPDOWN:
            return data.dropdown ? data.dropdown->currentValue : String("");
    }
    return String("");
}

JsonObject EffectParameter::toJson() const {
    JsonDocument doc;
    JsonObject obj = doc.to<JsonObject>();

    obj["name"] = name;
    obj["description"] = description;

    switch (type) {
        case ParameterType::SLIDER:
            obj["type"] = "slider";
            if (data.slider) {
                obj["min"] = data.slider->min;
                obj["max"] = data.slider->max;
                obj["default"] = data.slider->defaultValue;
                obj["current"] = data.slider->currentValue;
            }
            break;

        case ParameterType::TOGGLE:
            obj["type"] = "toggle";
            if (data.toggle) {
                obj["default"] = data.toggle->defaultValue;
                obj["current"] = data.toggle->currentValue;
            }
            break;

        case ParameterType::DROPDOWN:
            obj["type"] = "dropdown";
            if (data.dropdown) {
                JsonArray options = obj["options"].to<JsonArray>();
                for (const String& option : data.dropdown->options) {
                    options.add(option);
                }
                obj["default"] = data.dropdown->defaultValue;
                obj["current"] = data.dropdown->currentValue;
            }
            break;
    }

    return obj;
}

bool EffectParameter::fromJson(const JsonObject& json) {
    if (!json["type"].is<String>())
        return false;

    String typeStr = json["type"];

    cleanup();  // Clean up existing data

    name = json["name"] | "";
    description = json["description"] | "";

    if (typeStr == "slider") {
        type = ParameterType::SLIDER;
        int min = json["min"] | 0;
        int max = json["max"] | 255;
        int defaultVal = json["default"] | 128;
        int current = json["current"] | defaultVal;

        data.slider = new SliderParameter(min, max, defaultVal);
        data.slider->currentValue = current;
        return true;
    } else if (typeStr == "toggle") {
        type = ParameterType::TOGGLE;
        bool defaultVal = json["default"] | false;
        bool current = json["current"] | defaultVal;

        data.toggle = new ToggleParameter(defaultVal);
        data.toggle->currentValue = current;
        return true;
    } else if (typeStr == "dropdown") {
        type = ParameterType::DROPDOWN;
        JsonArray optionsArray = json["options"];
        std::vector<String> options;

        for (JsonVariant option : optionsArray) {
            options.push_back(option.as<String>());
        }

        String defaultVal = json["default"] | "";
        String current = json["current"] | defaultVal;

        data.dropdown = new DropdownParameter(options, defaultVal);
        data.dropdown->currentValue = current;
        return true;
    }

    return false;
}

void EffectParameter::cleanup() {
    switch (type) {
        case ParameterType::SLIDER:
            delete data.slider;
            data.slider = nullptr;
            break;
        case ParameterType::TOGGLE:
            delete data.toggle;
            data.toggle = nullptr;
            break;
        case ParameterType::DROPDOWN:
            delete data.dropdown;
            data.dropdown = nullptr;
            break;
    }
}