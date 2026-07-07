// GrillController.h — the pellet-grill state machine.
//
// Responsibilities:
//   * ignition sequence (prime -> igniter + fan -> confirm fire is lit)
//   * steady-state temperature hold via a windowed PID auger duty cycle
//   * Super Smoke mode (capped auger duty + reduced fan for a smoulder)
//   * controlled shutdown (burn out remaining pellets, run fan to cool)
//   * safety supervision (over-temp, ignition failure, flameout, sensor loss)
//
// The recipe engine sits ON TOP of this and only ever calls setSetpoint(),
// setSuperSmoke(), start() and shutdown(). All fire safety lives here so that a
// broken recipe can never bypass it.
#pragma once
#include <Arduino.h>
#include "hardware/Outputs.h"
#include "hardware/TempSensor.h"
#include "control/Pid.h"
#include "config.h"

enum class GrillState : uint8_t {
    OFF,        // idle, all loads off
    IGNITING,   // priming + igniter on, waiting for a confirmed temperature rise
    RUNNING,    // fire is lit, PID holding the setpoint
    SHUTDOWN,   // auger off, fan running to burn out and cool
    ERROR       // latched fault; requires clearError()
};

const char* grillStateName(GrillState s);

struct GrillStatus {
    GrillState state = GrillState::OFF;
    float setpointF = 0;
    float grillTempF = NAN;
    float augerDuty = 0;     // 0..1 commanded for the current window
    bool  augerOn = false;
    bool  igniterOn = false;
    bool  fanOn = false;
    bool  superSmoke = false;
    bool  lit = false;
    uint32_t secondsInState = 0;
    const char* errorReason = "";
};

class GrillController {
public:
    void begin(Outputs* out, TempSensor* temp);

    // High-level commands (used by the UI and the recipe engine).
    void start();                 // begin ignition (no-op if already active)
    void shutdown();              // controlled shutdown/cool-down
    void emergencyStop(const char* reason); // latch ERROR, kill auger+igniter
    void clearError();            // ERROR -> OFF (only if the fault has cleared)

    void setSetpoint(float f);
    void setSuperSmoke(bool on) { superSmoke_ = on; }
    void setPidGains(float kp, float ki, float kd) { pid_.setGains(kp, ki, kd); }

    void update();                // call every loop; internally rate-limited

    const GrillStatus& status() const { return status_; }
    bool isActive() const { return state_ == GrillState::IGNITING || state_ == GrillState::RUNNING; }

private:
    void enter(GrillState s);
    void runOff();
    void runIgniting(float dtS);
    void runRunning(float dtS);
    void runShutdown();
    void runError();

    void applyAuger(float duty);   // DC: variable speed; relay: windowed on/off
    void applyFan(float duty);     // DC: variable speed; relay: windowed on/off
    bool sensorHealthy() const;

    Outputs* out_ = nullptr;
    TempSensor* temp_ = nullptr;
    Pid pid_;

    GrillState state_ = GrillState::OFF;
    GrillStatus status_;
    float setpointF_ = KEEP_WARM_F;
    bool superSmoke_ = false;
    bool lit_ = false;

    uint32_t lastTickMs_ = 0;
    uint32_t stateEnterMs_ = 0;
    uint32_t augerWindowStartMs_ = 0;
    uint32_t fanWindowStartMs_ = 0;
    uint32_t igniteStartMs_ = 0;
    uint32_t flameoutSinceMs_ = 0;
    float igniteBaseTempF_ = NAN;
    float curAugerDuty_ = 0.0f;
    float curFanDuty_ = 1.0f;
    const char* errorReason_ = "";
};
