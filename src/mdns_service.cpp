#include "mdns_service.h"

LumicoreMDNSService::LumicoreMDNSService() : deviceName(""), mdnsName(""), initialized(false) {}

LumicoreMDNSService::~LumicoreMDNSService() {
    if (initialized) {
        MDNS.end();
    }
}

bool LumicoreMDNSService::begin(const String& deviceName) {
    Serial.println("Setting up mDNS...");

    this->deviceName = deviceName;

    if (MDNS.begin(deviceName.c_str())) {
        initialized = true;
        updateMDNSName();

        // Add default HTTP service
        addService("http", "tcp", 80);
        addService("lumicore", "tcp", 80);

        Serial.println("mDNS responder started: " + mdnsName);
        return true;
    } else {
        Serial.println("Error setting up mDNS responder");
        return false;
    }
}

void LumicoreMDNSService::process() {
    if (initialized) {
        // mDNS processing is handled automatically by the ESP32 framework
        // This method is here for future extensions if needed
    }
}

String LumicoreMDNSService::getDeviceName() const {
    return deviceName;
}

String LumicoreMDNSService::getMDNSName() const {
    return mdnsName;
}

bool LumicoreMDNSService::addService(const String& service, const String& protocol, uint16_t port) {
    if (!initialized) {
        return false;
    }

    MDNS.addService(service.c_str(), protocol.c_str(), port);
    Serial.println("Added mDNS service: " + service + "." + protocol + " on port " + String(port));
    return true;
}

void LumicoreMDNSService::updateMDNSName() {
    mdnsName = deviceName + ".local";
}