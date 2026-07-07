// StatusJson.h — single source of truth for the device status payload.
//
// Both the REST API (GET /api/status) and the MQTT state topic serialise the
// exact same structure, so a client can subscribe to either transport and get
// identical fields.
#pragma once
#include <ArduinoJson.h>
#include "control/GrillController.h"
#include "recipe/RecipeEngine.h"
#include "hardware/TempSensor.h"
#include "net/WifiManager.h"

void buildStatusJson(JsonObject root,
                     GrillController& grill,
                     RecipeEngine& engine,
                     TempSensor& temp,
                     WifiManager& wifi);
