#include "net/WifiManager.h"
#include <WiFi.h>
#include "config.h"

void WifiManager::begin(const DeviceConfig& cfg) {
    ssid_ = cfg.wifiSsid;
    pass_ = cfg.wifiPass;
    hostname_ = cfg.hostname.length() ? cfg.hostname : net_defaults::HOSTNAME;

    WiFi.setHostname(hostname_.c_str());
    if (ssid_.length()) {
        station_ = true;
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid_.c_str(), pass_.c_str());
        lastAttemptMs_ = millis();
    } else {
        station_ = false;
        WiFi.mode(WIFI_AP);
        WiFi.softAP(net_defaults::AP_SSID, net_defaults::AP_PASS);
    }
}

void WifiManager::loop() {
    if (!station_) return;
    if (WiFi.status() == WL_CONNECTED) return;
    // Retry the join every 15 s without blocking the control loop.
    if (millis() - lastAttemptMs_ > 15000) {
        lastAttemptMs_ = millis();
        WiFi.disconnect();
        WiFi.begin(ssid_.c_str(), pass_.c_str());
    }
}

bool WifiManager::connected() const {
    return station_ ? WiFi.status() == WL_CONNECTED : true;
}

IPAddress WifiManager::ip() const {
    return station_ ? WiFi.localIP() : WiFi.softAPIP();
}

String WifiManager::modeString() const {
    if (!station_) return "AP";
    return WiFi.status() == WL_CONNECTED ? "STA" : "STA(connecting)";
}
