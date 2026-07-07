#include "net/StatusJson.h"
#include <math.h>

static void putTemp(JsonObject o, const char* key, float f) {
    if (isnan(f)) o[key] = nullptr;
    else o[key] = roundf(f * 10) / 10.0f;
}

void buildStatusJson(JsonObject root,
                     GrillController& grill,
                     RecipeEngine& engine,
                     TempSensor& temp,
                     WifiManager& wifi) {
    root["fw"] = OPENEMBER_VERSION;
    root["uptimeS"] = (uint32_t)(millis() / 1000);

    // --- grill ---
    const GrillStatus& g = grill.status();
    JsonObject gr = root["grill"].to<JsonObject>();
    gr["state"] = grillStateName(g.state);
    putTemp(gr, "tempF", g.grillTempF);
    gr["setpointF"] = g.setpointF;
    gr["augerOn"] = g.augerOn;
    gr["augerDuty"] = roundf(g.augerDuty * 100) / 100.0f;
    gr["igniterOn"] = g.igniterOn;
    gr["fanOn"] = g.fanOn;
    gr["superSmoke"] = g.superSmoke;
    gr["lit"] = g.lit;
    gr["secondsInState"] = g.secondsInState;
    if (g.state == GrillState::ERROR) gr["error"] = g.errorReason;

    // --- probes ---
    JsonArray probes = root["probes"].to<JsonArray>();
    for (uint8_t i = 0; i < PROBE_COUNT; i++) {
        JsonObject p = probes.add<JsonObject>();
        p["index"] = i;
        p["connected"] = temp.probeConnected(i);
        putTemp(p, "tempF", temp.probeTempF(i));
    }

    // --- cook (Make Now) ---
    const CookStatus& c = engine.status();
    JsonObject co = root["cook"].to<JsonObject>();
    co["state"] = cookStateName(c.state);
    if (engine.hasRecipe()) {
        co["recipe"] = c.recipeName;
        co["stepIndex"] = c.stepIndex;
        co["stepCount"] = c.stepCount;
        co["stepName"] = c.stepName;
        co["stepSetpointF"] = c.stepSetpointF;
        co["stepSuperSmoke"] = c.stepSuperSmoke;
        co["advanceType"] = c.advanceType;
        co["stepProgress"] = roundf(c.stepProgress * 100) / 100.0f;
        co["stepElapsedS"] = c.stepElapsedS;
        co["stepRemainingS"] = c.stepRemainingS;
        co["percentComplete"] = c.percentComplete;
        if (String(c.advanceType) == "probe") {
            co["probeIndex"] = c.probeIndex;
            co["probeTargetF"] = c.probeTargetF;
        }
    }

    // --- net ---
    JsonObject n = root["net"].to<JsonObject>();
    n["mode"] = wifi.modeString();
    n["connected"] = wifi.connected();
    n["ip"] = wifi.ip().toString();
}
