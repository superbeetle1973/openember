#include "storage/Storage.h"
#include <LittleFS.h>

static const char* CONFIG_PATH = "/config.json";
static const char* RESUME_PATH = "/resume.json";
static const char* RECIPE_DIR  = "/recipes";

bool Storage::begin() {
    // format-on-fail so a virgin board comes up cleanly.
    mounted_ = LittleFS.begin(true);
    if (mounted_ && !LittleFS.exists(RECIPE_DIR)) {
        LittleFS.mkdir(RECIPE_DIR);
    }
    return mounted_;
}

String Storage::recipePath(const char* id) {
    return String(RECIPE_DIR) + "/" + id + ".json";
}

// --- config ---------------------------------------------------------------

bool Storage::loadConfig(DeviceConfig& cfg) {
    if (!mounted_ || !LittleFS.exists(CONFIG_PATH)) return false;
    File f = LittleFS.open(CONFIG_PATH, "r");
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;

    cfg.wifiSsid = doc["wifiSsid"] | "";
    cfg.wifiPass = doc["wifiPass"] | "";
    cfg.hostname = doc["hostname"] | "openember";
    cfg.kp = doc["kp"] | 0.0f;
    cfg.ki = doc["ki"] | 0.0f;
    cfg.kd = doc["kd"] | 0.0f;
    cfg.grillOffsetF = doc["grillOffsetF"] | 0.0f;
    cfg.mqttHost = doc["mqttHost"] | "";
    cfg.mqttPort = doc["mqttPort"] | 1883;
    cfg.mqttUser = doc["mqttUser"] | "";
    cfg.mqttPass = doc["mqttPass"] | "";
    cfg.haDiscovery = doc["haDiscovery"] | true;
    return true;
}

bool Storage::saveConfig(const DeviceConfig& cfg) {
    if (!mounted_) return false;
    JsonDocument doc;
    doc["wifiSsid"] = cfg.wifiSsid;
    doc["wifiPass"] = cfg.wifiPass;
    doc["hostname"] = cfg.hostname;
    doc["kp"] = cfg.kp;
    doc["ki"] = cfg.ki;
    doc["kd"] = cfg.kd;
    doc["grillOffsetF"] = cfg.grillOffsetF;
    doc["mqttHost"] = cfg.mqttHost;
    doc["mqttPort"] = cfg.mqttPort;
    doc["mqttUser"] = cfg.mqttUser;
    doc["mqttPass"] = cfg.mqttPass;
    doc["haDiscovery"] = cfg.haDiscovery;
    File f = LittleFS.open(CONFIG_PATH, "w");
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    return true;
}

// --- recipes --------------------------------------------------------------

bool Storage::saveRecipe(const Recipe& r) {
    if (!mounted_ || !r.valid()) return false;
    JsonDocument doc;
    r.toJson(doc.to<JsonObject>());
    File f = LittleFS.open(recipePath(r.id), "w");
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    return true;
}

bool Storage::loadRecipe(const char* id, Recipe& out) {
    if (!mounted_) return false;
    String path = recipePath(id);
    if (!LittleFS.exists(path)) return false;
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;
    return out.fromJson(doc.as<JsonObjectConst>());
}

bool Storage::deleteRecipe(const char* id) {
    if (!mounted_) return false;
    String path = recipePath(id);
    if (!LittleFS.exists(path)) return false;
    return LittleFS.remove(path);
}

void Storage::listRecipes(JsonArray arr) {
    if (!mounted_) return;
    File dir = LittleFS.open(RECIPE_DIR);
    if (!dir || !dir.isDirectory()) return;
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
        if (f.isDirectory()) continue;
        JsonDocument doc;
        if (deserializeJson(doc, f) == DeserializationError::Ok) {
            JsonObject o = arr.add<JsonObject>();
            o["id"] = doc["id"];
            o["name"] = doc["name"];
            o["stepCount"] = doc["steps"].size();
        }
        f.close();
    }
}

// --- resume ---------------------------------------------------------------

bool Storage::loadResume(ResumeState& st) {
    if (!mounted_ || !LittleFS.exists(RESUME_PATH)) return false;
    File f = LittleFS.open(RESUME_PATH, "r");
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;
    st.active = doc["active"] | false;
    strncpy(st.recipeId, doc["recipeId"] | "", sizeof(st.recipeId) - 1);
    st.stepIndex = doc["stepIndex"] | 0;
    st.paused = doc["paused"] | false;
    return st.active;
}

bool Storage::saveResume(const ResumeState& st) {
    if (!mounted_) return false;
    JsonDocument doc;
    doc["active"] = st.active;
    doc["recipeId"] = st.recipeId;
    doc["stepIndex"] = st.stepIndex;
    doc["paused"] = st.paused;
    File f = LittleFS.open(RESUME_PATH, "w");
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    return true;
}

void Storage::clearResume() {
    if (mounted_ && LittleFS.exists(RESUME_PATH)) LittleFS.remove(RESUME_PATH);
}
