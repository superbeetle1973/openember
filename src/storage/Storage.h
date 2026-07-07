// Storage.h — LittleFS persistence for config, recipes, and resume state.
//
// Layout on the flash filesystem:
//   /config.json            device + PID + Wi-Fi + MQTT settings
//   /recipes/<id>.json       one file per recipe
//   /resume.json             the in-progress cook, so it survives a reboot
//   /www/                    the web UI (index.html, app.js, style.css)
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "recipe/Recipe.h"

struct DeviceConfig {
    String wifiSsid;
    String wifiPass;
    String hostname   = "openember";
    // PID gains (fall back to compile-time defaults when 0).
    float  kp = 0, ki = 0, kd = 0;
    float  grillOffsetF = 0;
    // MQTT (optional). Empty host disables MQTT.
    String mqttHost;
    uint16_t mqttPort = 1883;
    String mqttUser;
    String mqttPass;
    bool   haDiscovery = true;   // publish Home Assistant MQTT discovery
};

struct ResumeState {
    bool     active = false;
    char     recipeId[40] = {0};
    uint8_t  stepIndex = 0;
    bool     paused = false;
};

class Storage {
public:
    bool begin();                     // mount LittleFS (formats on first run)

    // --- config ---
    bool loadConfig(DeviceConfig& cfg);
    bool saveConfig(const DeviceConfig& cfg);

    // --- recipes ---
    bool saveRecipe(const Recipe& r);         // writes /recipes/<id>.json
    bool loadRecipe(const char* id, Recipe& out);
    bool deleteRecipe(const char* id);
    // Append a JSON array of {id,name,stepCount} for every stored recipe.
    void listRecipes(JsonArray arr);

    // --- resume ---
    bool loadResume(ResumeState& st);
    bool saveResume(const ResumeState& st);
    void clearResume();

    bool mounted() const { return mounted_; }

private:
    bool mounted_ = false;
    static String recipePath(const char* id);
};
