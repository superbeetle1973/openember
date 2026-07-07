// WifiManager.h — connect to the configured Wi-Fi, or fall back to a setup AP.
//
// If station credentials are present we try to join that network. If they are
// missing or the join fails, we bring up an open-configuration SoftAP
// (OpenEmber-Setup) so the user can reach the web UI and enter credentials.
#pragma once
#include <Arduino.h>
#include "storage/Storage.h"

class WifiManager {
public:
    void begin(const DeviceConfig& cfg);
    void loop();                 // handles reconnection backoff

    bool isStation() const { return station_; }
    bool connected() const;
    IPAddress ip() const;
    String    modeString() const;

private:
    bool station_ = false;
    uint32_t lastAttemptMs_ = 0;
    String ssid_, pass_, hostname_;
};
