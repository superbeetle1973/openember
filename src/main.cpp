// main.cpp — OpenEmber firmware entry point.
//
// Boot order matters for safety: outputs are forced OFF before anything else,
// then sensors come up, then the controller, and only then networking. The
// control loop runs continuously and is never blocked by network I/O (the web
// server is async and MQTT/Wi-Fi work is non-blocking).
#include <Arduino.h>
#include "config.h"
#include "pins.h"
#include "hardware/Outputs.h"
#include "hardware/TempSensor.h"
#include "control/GrillController.h"
#include "recipe/RecipeEngine.h"
#include "storage/Storage.h"
#include "net/WifiManager.h"
#include "net/WebServer.h"
#include "net/MqttClient.h"

static Outputs        outputs;
static TempSensor     tempSensor;          // defaults: PT1000 RTD (1000/4300)
static GrillController grill;
static RecipeEngine   engine;
static Storage        storage;
static WifiManager    wifi;
static WebUi          web;
static MqttClient     mqtt;
static DeviceConfig   config;

static uint32_t lastSensorMs = 0;
static uint32_t lastBeatMs = 0;

void setup() {
    Serial.begin(115200);
    delay(50);
    Serial.printf("\nOpenEmber %s booting\n", OPENEMBER_VERSION);

    // 1) Loads OFF first — nothing should energise before we are in control.
    outputs.begin();
    pinMode(PIN_STATUS_LED, OUTPUT);

    // 2) Persistence + config (falls back to compile-time defaults).
    storage.begin();
    storage.loadConfig(config);

    // 3) Sensors.
    tempSensor.begin();
    tempSensor.setGrillOffsetF(config.grillOffsetF);

    // 4) Controller with configured (or default) PID gains.
    grill.begin(&outputs, &tempSensor);
    grill.setPidGains(config.kp ? config.kp : pid_defaults::KP,
                      config.ki ? config.ki : pid_defaults::KI,
                      config.kd ? config.kd : pid_defaults::KD);

    // 5) Recipe engine + resume an interrupted cook (comes back PAUSED).
    engine.begin(&grill, &tempSensor, &storage);
    if (engine.restoreFromStorage())
        Serial.println("Restored an interrupted cook (paused — confirm to resume)");

    // 6) Networking last.
    wifi.begin(config);
    web.begin(&grill, &engine, &tempSensor, &storage, &wifi, &config);
    mqtt.begin(&grill, &engine, &tempSensor, &storage, &wifi, &config);

    Serial.printf("Wi-Fi %s  http://%s/\n",
                  wifi.modeString().c_str(), wifi.ip().toString().c_str());
}

void loop() {
    uint32_t now = millis();

    // Sample sensors at ~2 Hz (SPI + ADC); the controller consumes the latest.
    if (now - lastSensorMs >= 500) {
        lastSensorMs = now;
        tempSensor.update();
    }

    grill.update();     // internally rate-limited to control::TICK_MS
    engine.update();
    wifi.loop();
    mqtt.loop();

    // Heartbeat: slow blink normally, fast blink on a latched fault.
    uint32_t beat = (grill.status().state == GrillState::ERROR) ? 150 : 1000;
    if (now - lastBeatMs >= beat) {
        lastBeatMs = now;
        digitalWrite(PIN_STATUS_LED, !digitalRead(PIN_STATUS_LED));
    }
}
