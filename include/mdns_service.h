#pragma once

#include <Arduino.h>

#include <ESPmDNS.h>

class LumicoreMDNSService {
   public:
    LumicoreMDNSService();
    ~LumicoreMDNSService();

    bool begin(const String& deviceName);
    void process();

    String getDeviceName() const;
    String getMDNSName() const;

    // Service management
    bool addService(const String& service, const String& protocol, uint16_t port);

   private:
    String deviceName;
    String mdnsName;
    bool initialized;

    void updateMDNSName();
};