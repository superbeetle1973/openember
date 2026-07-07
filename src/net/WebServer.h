// WebServer.h — REST API + static web UI, served over HTTP.
//
// Endpoints (all JSON):
//   GET  /api/status
//   POST /api/grill/setpoint      {"tempF": 225}
//   POST /api/grill/supersmoke    {"on": true}
//   POST /api/grill/start
//   POST /api/grill/shutdown
//   POST /api/grill/clear
//   GET  /api/recipes
//   GET  /api/recipes?id=<id>
//   POST /api/recipes             <recipe json>          (create/replace)
//   POST /api/recipes/delete      {"id": "<id>"}
//   POST /api/cook/load           {"id": "<id>"}
//   POST /api/cook/begin
//   POST /api/cook/stop
//   POST /api/cook/resume
//   POST /api/cook/next
//   POST /api/cook/cancel
//   GET  /api/config              (secrets redacted)
//   POST /api/config              <config json>
//
// The UI in data/www is served for every other path; "/" returns index.html.
#pragma once
#include <Arduino.h>
#include "control/GrillController.h"
#include "recipe/RecipeEngine.h"
#include "hardware/TempSensor.h"
#include "storage/Storage.h"
#include "net/WifiManager.h"

class AsyncWebServer;

class WebUi {
public:
    WebUi();
    void begin(GrillController* grill, RecipeEngine* engine, TempSensor* temp,
               Storage* store, WifiManager* wifi, DeviceConfig* cfg);

private:
    AsyncWebServer* server_ = nullptr;
    GrillController* grill_ = nullptr;
    RecipeEngine* engine_ = nullptr;
    TempSensor* temp_ = nullptr;
    Storage* store_ = nullptr;
    WifiManager* wifi_ = nullptr;
    DeviceConfig* cfg_ = nullptr;

    void routes();
};
