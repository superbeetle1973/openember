#include "net/MqttClient.h"
#include "net/StatusJson.h"
#include <math.h>

void MqttClient::begin(GrillController* grill, RecipeEngine* engine, TempSensor* temp,
                       Storage* store, WifiManager* wifi, DeviceConfig* cfg) {
    grill_ = grill; engine_ = engine; temp_ = temp;
    store_ = store; wifi_ = wifi; cfg_ = cfg;
    enabled_ = cfg_->mqttHost.length() > 0;
    if (!enabled_) return;
    mqtt_.setBufferSize(1536);
    mqtt_.setServer(cfg_->mqttHost.c_str(), cfg_->mqttPort);
    mqtt_.setCallback([this](char* t, uint8_t* p, unsigned int l) { onMessage(t, p, l); });
}

void MqttClient::loop() {
    if (!enabled_ || !wifi_->connected()) return;
    if (!mqtt_.connected()) {
        if (millis() - lastReconnectMs_ < 5000) return;
        lastReconnectMs_ = millis();
        if (!reconnect()) return;
    }
    mqtt_.loop();
    if (millis() - lastPublishMs_ > 3000) {
        lastPublishMs_ = millis();
        publishState();
    }
}

bool MqttClient::reconnect() {
    String avail = base() + "/availability";
    bool connected = mqtt_.connect(
        base().c_str(),
        cfg_->mqttUser.length() ? cfg_->mqttUser.c_str() : nullptr,
        cfg_->mqttPass.length() ? cfg_->mqttPass.c_str() : nullptr,
        avail.c_str(), 0, true, "offline");
    if (!connected) return false;

    mqtt_.publish(avail.c_str(), "online", true);
    String cmd = base() + "/cmd/#";
    mqtt_.subscribe(cmd.c_str());
    if (cfg_->haDiscovery && !discoverySent_) { publishDiscovery(); discoverySent_ = true; }
    return true;
}

void MqttClient::onMessage(char* topic, uint8_t* payload, unsigned int len) {
    String t(topic);
    String msg;
    msg.reserve(len);
    for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
    msg.trim();

    String b = base();
    if (t == b + "/cmd/setpoint") {
        float v = msg.toFloat();
        if (v > 0 && engine_->status().state != CookState::RUNNING) grill_->setSetpoint(v);
    } else if (t == b + "/cmd/supersmoke") {
        if (engine_->status().state != CookState::RUNNING)
            grill_->setSuperSmoke(msg == "on" || msg == "true" || msg == "1");
    } else if (t == b + "/cmd/power") {
        if (msg == "start") grill_->start();
        else if (msg == "shutdown") grill_->shutdown();
        else if (msg == "clear") grill_->clearError();
    } else if (t == b + "/cmd/cook") {
        if (msg == "stop") engine_->stop();
        else if (msg == "resume") engine_->resume();
        else if (msg == "next") engine_->nextStep();
        else if (msg == "cancel") engine_->cancel();
        else {
            // Treat the payload as a recipe id: load and begin immediately.
            Recipe r;
            if (store_->loadRecipe(msg.c_str(), r) && engine_->load(r)) engine_->beginCook();
        }
    }
}

void MqttClient::publishState() {
    JsonDocument doc;
    buildStatusJson(doc.to<JsonObject>(), *grill_, *engine_, *temp_, *wifi_);
    String out;
    serializeJson(doc, out);
    String topic = base() + "/state";
    mqtt_.publish(topic.c_str(), out.c_str(), true);
}

// Publish a minimal set of Home Assistant MQTT-discovery configs so the grill,
// its setpoint, Super Smoke, and probes appear automatically. Values are read
// from the retained <base>/state JSON via value_template.
void MqttClient::publishDiscovery() {
    String b = base();
    String stateTopic = b + "/state";
    String availTopic = b + "/availability";

    auto device = [&](JsonObject dev) {
        JsonArray ids = dev["ids"].to<JsonArray>();
        ids.add(b);
        dev["name"] = "OpenEmber Grill";
        dev["mf"] = "OpenEmber";
        dev["mdl"] = "ESP32 Pellet Controller";
        dev["sw"] = OPENEMBER_VERSION;
    };

    auto publishCfg = [&](const String& component, const String& objId, JsonDocument& doc) {
        doc["avty_t"] = availTopic;
        device(doc["dev"].to<JsonObject>());
        String topic = "homeassistant/" + component + "/" + b + "/" + objId + "/config";
        String out; serializeJson(doc, out);
        mqtt_.publish(topic.c_str(), out.c_str(), true);
    };

    { // grill temperature sensor
        JsonDocument d;
        d["name"] = "Grill Temperature";
        d["uniq_id"] = b + "_grill_temp";
        d["stat_t"] = stateTopic;
        d["unit_of_meas"] = "°F";
        d["dev_cla"] = "temperature";
        d["val_tpl"] = "{{ value_json.grill.tempF }}";
        publishCfg("sensor", "grill_temp", d);
    }
    { // grill state
        JsonDocument d;
        d["name"] = "Grill State";
        d["uniq_id"] = b + "_grill_state";
        d["stat_t"] = stateTopic;
        d["val_tpl"] = "{{ value_json.grill.state }}";
        publishCfg("sensor", "grill_state", d);
    }
    for (uint8_t i = 0; i < PROBE_COUNT; i++) {
        JsonDocument d;
        d["name"] = String("Meat Probe ") + (i + 1);
        d["uniq_id"] = b + "_probe" + i;
        d["stat_t"] = stateTopic;
        d["unit_of_meas"] = "°F";
        d["dev_cla"] = "temperature";
        d["val_tpl"] = String("{{ value_json.probes[") + i + "].tempF }}";
        publishCfg("sensor", String("probe") + i, d);
    }
    { // setpoint as a HA number entity
        JsonDocument d;
        d["name"] = "Grill Setpoint";
        d["uniq_id"] = b + "_setpoint";
        d["stat_t"] = stateTopic;
        d["cmd_t"] = b + "/cmd/setpoint";
        d["val_tpl"] = "{{ value_json.grill.setpointF }}";
        d["min"] = (int)TEMP_MIN_F; d["max"] = (int)TEMP_MAX_F; d["step"] = 5;
        d["unit_of_meas"] = "°F";
        publishCfg("number", "setpoint", d);
    }
    { // Super Smoke switch
        JsonDocument d;
        d["name"] = "Super Smoke";
        d["uniq_id"] = b + "_supersmoke";
        d["stat_t"] = stateTopic;
        d["cmd_t"] = b + "/cmd/supersmoke";
        d["val_tpl"] = "{{ 'on' if value_json.grill.superSmoke else 'off' }}";
        d["pl_on"] = "on"; d["pl_off"] = "off";
        publishCfg("switch", "supersmoke", d);
    }
}
