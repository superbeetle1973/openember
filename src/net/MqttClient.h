// MqttClient.h — optional MQTT bridge with Home Assistant auto-discovery.
//
// Topics (base = hostname, default "openember"):
//   <base>/state              retained JSON status (same shape as GET /api/status)
//   <base>/availability       "online" / "offline" (LWT)
//   <base>/cmd/setpoint       payload: temperature in °F
//   <base>/cmd/supersmoke     payload: "on" / "off"
//   <base>/cmd/power          payload: "start" / "shutdown"
//   <base>/cmd/cook           payload: "<recipeId>" to load+begin, "stop"/"resume"/"next"
//
// MQTT is disabled when cfg.mqttHost is empty.
#pragma once
#include <Arduino.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include "control/GrillController.h"
#include "recipe/RecipeEngine.h"
#include "hardware/TempSensor.h"
#include "storage/Storage.h"
#include "net/WifiManager.h"

class MqttClient {
public:
    void begin(GrillController* grill, RecipeEngine* engine, TempSensor* temp,
               Storage* store, WifiManager* wifi, DeviceConfig* cfg);
    void loop();

private:
    bool reconnect();
    void onMessage(char* topic, uint8_t* payload, unsigned int len);
    void publishState();
    void publishDiscovery();
    String base() const { return cfg_ ? cfg_->hostname : String("openember"); }

    WiFiClient net_;
    PubSubClient mqtt_{net_};
    GrillController* grill_ = nullptr;
    RecipeEngine* engine_ = nullptr;
    TempSensor* temp_ = nullptr;
    Storage* store_ = nullptr;
    WifiManager* wifi_ = nullptr;
    DeviceConfig* cfg_ = nullptr;

    bool enabled_ = false;
    bool discoverySent_ = false;
    uint32_t lastPublishMs_ = 0;
    uint32_t lastReconnectMs_ = 0;
};
