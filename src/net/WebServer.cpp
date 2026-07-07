#include "net/WebServer.h"
#include "net/StatusJson.h"
#include "config.h"
#include <ESPAsyncWebServer.h>
#include <AsyncJson.h>
#include <LittleFS.h>

WebUi::WebUi() {}

static void sendJson(AsyncWebServerRequest* req, int code, JsonDocument& doc) {
    String out;
    serializeJson(doc, out);
    req->send(code, "application/json", out);
}

static void ok(AsyncWebServerRequest* req, const char* msg = "ok") {
    JsonDocument d; d["ok"] = true; d["msg"] = msg;
    sendJson(req, 200, d);
}
static void fail(AsyncWebServerRequest* req, int code, const char* msg) {
    JsonDocument d; d["ok"] = false; d["error"] = msg;
    sendJson(req, code, d);
}

void WebUi::begin(GrillController* grill, RecipeEngine* engine, TempSensor* temp,
                  Storage* store, WifiManager* wifi, DeviceConfig* cfg) {
    grill_ = grill; engine_ = engine; temp_ = temp;
    store_ = store; wifi_ = wifi; cfg_ = cfg;
    server_ = new AsyncWebServer(net_defaults::HTTP_PORT);
    routes();
    server_->begin();
}

void WebUi::routes() {
    AsyncWebServer& s = *server_;

    // --- status ---
    s.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest* req) {
        JsonDocument doc;
        buildStatusJson(doc.to<JsonObject>(), *grill_, *engine_, *temp_, *wifi_);
        sendJson(req, 200, doc);
    });

    // --- grill setpoint ---
    s.addHandler(new AsyncCallbackJsonWebHandler("/api/grill/setpoint",
        [this](AsyncWebServerRequest* req, JsonVariant json) {
            float t = json["tempF"] | NAN;
            if (isnan(t)) return fail(req, 400, "tempF required");
            // While a Make Now cook owns the grill, manual setpoint is ignored.
            if (engine_->status().state == CookState::RUNNING)
                return fail(req, 409, "cook running; controls locked");
            grill_->setSetpoint(t);
            ok(req);
        }));

    s.addHandler(new AsyncCallbackJsonWebHandler("/api/grill/supersmoke",
        [this](AsyncWebServerRequest* req, JsonVariant json) {
            if (engine_->status().state == CookState::RUNNING)
                return fail(req, 409, "cook running; controls locked");
            grill_->setSuperSmoke(json["on"] | false);
            ok(req);
        }));

    s.on("/api/grill/start", HTTP_POST, [this](AsyncWebServerRequest* req) {
        grill_->start(); ok(req);
    });
    s.on("/api/grill/shutdown", HTTP_POST, [this](AsyncWebServerRequest* req) {
        grill_->shutdown(); ok(req);
    });
    s.on("/api/grill/clear", HTTP_POST, [this](AsyncWebServerRequest* req) {
        grill_->clearError();
        if (grill_->status().state == GrillState::ERROR)
            return fail(req, 409, "grill not cool yet or sensor still faulted");
        ok(req);
    });

    // --- recipes ---
    s.on("/api/recipes", HTTP_GET, [this](AsyncWebServerRequest* req) {
        if (req->hasParam("id")) {
            Recipe r;
            if (!store_->loadRecipe(req->getParam("id")->value().c_str(), r))
                return fail(req, 404, "recipe not found");
            JsonDocument doc; r.toJson(doc.to<JsonObject>());
            return sendJson(req, 200, doc);
        }
        JsonDocument doc;
        store_->listRecipes(doc.to<JsonArray>());
        sendJson(req, 200, doc);
    });

    s.addHandler(new AsyncCallbackJsonWebHandler("/api/recipes",
        [this](AsyncWebServerRequest* req, JsonVariant json) {
            Recipe r;
            if (!r.fromJson(json.as<JsonObjectConst>()))
                return fail(req, 400, "invalid recipe (need id + steps, <=16 steps)");
            if (!store_->saveRecipe(r)) return fail(req, 500, "save failed");
            ok(req, r.id);
        }));

    s.addHandler(new AsyncCallbackJsonWebHandler("/api/recipes/delete",
        [this](AsyncWebServerRequest* req, JsonVariant json) {
            const char* id = json["id"] | "";
            if (!id[0] || !store_->deleteRecipe(id)) return fail(req, 404, "not found");
            ok(req);
        }));

    // --- cook (Make Now) ---
    s.addHandler(new AsyncCallbackJsonWebHandler("/api/cook/load",
        [this](AsyncWebServerRequest* req, JsonVariant json) {
            const char* id = json["id"] | "";
            Recipe r;
            if (!id[0] || !store_->loadRecipe(id, r)) return fail(req, 404, "recipe not found");
            if (!engine_->load(r)) return fail(req, 400, "recipe invalid");
            ok(req);
        }));
    s.on("/api/cook/begin", HTTP_POST, [this](AsyncWebServerRequest* req) {
        if (!engine_->beginCook()) return fail(req, 409, "no recipe loaded");
        ok(req);
    });
    s.on("/api/cook/stop", HTTP_POST, [this](AsyncWebServerRequest* req) {
        engine_->stop(); ok(req);
    });
    s.on("/api/cook/resume", HTTP_POST, [this](AsyncWebServerRequest* req) {
        if (!engine_->resume()) return fail(req, 409, "nothing to resume");
        ok(req);
    });
    s.on("/api/cook/next", HTTP_POST, [this](AsyncWebServerRequest* req) {
        engine_->nextStep(); ok(req);
    });
    s.on("/api/cook/cancel", HTTP_POST, [this](AsyncWebServerRequest* req) {
        engine_->cancel(); ok(req);
    });

    // --- config ---
    s.on("/api/config", HTTP_GET, [this](AsyncWebServerRequest* req) {
        JsonDocument doc;
        doc["hostname"] = cfg_->hostname;
        doc["wifiSsid"] = cfg_->wifiSsid;         // SSID shown, password redacted
        doc["wifiPass"] = cfg_->wifiPass.length() ? "********" : "";
        doc["kp"] = cfg_->kp; doc["ki"] = cfg_->ki; doc["kd"] = cfg_->kd;
        doc["grillOffsetF"] = cfg_->grillOffsetF;
        doc["mqttHost"] = cfg_->mqttHost;
        doc["mqttPort"] = cfg_->mqttPort;
        doc["mqttUser"] = cfg_->mqttUser;
        doc["mqttPass"] = cfg_->mqttPass.length() ? "********" : "";
        doc["haDiscovery"] = cfg_->haDiscovery;
        sendJson(req, 200, doc);
    });

    s.addHandler(new AsyncCallbackJsonWebHandler("/api/config",
        [this](AsyncWebServerRequest* req, JsonVariant json) {
            JsonObjectConst o = json.as<JsonObjectConst>();
            if (o["hostname"].is<const char*>()) cfg_->hostname = (const char*)o["hostname"];
            if (o["wifiSsid"].is<const char*>()) cfg_->wifiSsid = (const char*)o["wifiSsid"];
            // Only overwrite secrets when a real (non-redacted) value is sent.
            if (o["wifiPass"].is<const char*>()) {
                String v = (const char*)o["wifiPass"];
                if (v != "********") cfg_->wifiPass = v;
            }
            if (o["kp"].is<float>()) cfg_->kp = o["kp"];
            if (o["ki"].is<float>()) cfg_->ki = o["ki"];
            if (o["kd"].is<float>()) cfg_->kd = o["kd"];
            if (o["grillOffsetF"].is<float>()) cfg_->grillOffsetF = o["grillOffsetF"];
            if (o["mqttHost"].is<const char*>()) cfg_->mqttHost = (const char*)o["mqttHost"];
            if (o["mqttPort"].is<int>()) cfg_->mqttPort = o["mqttPort"];
            if (o["mqttUser"].is<const char*>()) cfg_->mqttUser = (const char*)o["mqttUser"];
            if (o["mqttPass"].is<const char*>()) {
                String v = (const char*)o["mqttPass"];
                if (v != "********") cfg_->mqttPass = v;
            }
            if (o["haDiscovery"].is<bool>()) cfg_->haDiscovery = o["haDiscovery"];

            // Apply what we safely can live; the rest takes effect on reboot.
            grill_->setPidGains(cfg_->kp ? cfg_->kp : pid_defaults::KP,
                                cfg_->ki ? cfg_->ki : pid_defaults::KI,
                                cfg_->kd ? cfg_->kd : pid_defaults::KD);
            temp_->setGrillOffsetF(cfg_->grillOffsetF);
            if (!store_->saveConfig(*cfg_)) return fail(req, 500, "save failed");
            ok(req, "saved (network changes apply on reboot)");
        }));

    // --- static UI ---
    s.serveStatic("/", LittleFS, "/www/").setDefaultFile("index.html");
    s.onNotFound([](AsyncWebServerRequest* req) {
        // SPA fallback so client-side routes still load the app shell.
        if (LittleFS.exists("/www/index.html"))
            req->send(LittleFS, "/www/index.html", "text/html");
        else
            req->send(404, "text/plain", "OpenEmber: web UI not uploaded (pio run -t uploadfs)");
    });
}
