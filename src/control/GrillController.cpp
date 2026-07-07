#include "control/GrillController.h"
#include <math.h>

// Fixed feed rate used only while trying to establish a fire.
static constexpr float    IGNITE_AUGER_DUTY = 0.55f;
static constexpr uint32_t FAN_WINDOW_MS     = 12000;
// DC variable-speed drive: the slowest speed at which the auger still reliably
// turns and meters pellets, and a brief reverse "un-jam" kick at ignition.
static constexpr float    AUGER_MIN_SPEED   = 0.25f;
static constexpr float    FAN_MIN_SPEED     = 0.30f;
static constexpr uint32_t UNJAM_MS          = 1200;

const char* grillStateName(GrillState s) {
    switch (s) {
        case GrillState::OFF:      return "OFF";
        case GrillState::IGNITING: return "IGNITING";
        case GrillState::RUNNING:  return "RUNNING";
        case GrillState::SHUTDOWN: return "SHUTDOWN";
        case GrillState::ERROR:    return "ERROR";
    }
    return "?";
}

void GrillController::begin(Outputs* out, TempSensor* temp) {
    out_ = out;
    temp_ = temp;
    pid_.setGains(pid_defaults::KP, pid_defaults::KI, pid_defaults::KD);
    pid_.setOutputLimits(0.0f, 1.0f);
    enter(GrillState::OFF);
}

void GrillController::enter(GrillState s) {
    state_ = s;
    stateEnterMs_ = millis();
    augerWindowStartMs_ = stateEnterMs_;
    fanWindowStartMs_ = stateEnterMs_;
    if (s == GrillState::OFF || s == GrillState::ERROR) {
        lit_ = false;
    }
}

void GrillController::setSetpoint(float f) {
    if (f < TEMP_MIN_F) f = TEMP_MIN_F;
    if (f > TEMP_MAX_F) f = TEMP_MAX_F;
    setpointF_ = f;
}

void GrillController::start() {
    if (isActive()) return;
    if (state_ == GrillState::ERROR) return;      // must clearError() first
    if (!sensorHealthy()) { emergencyStop("no grill temp sensor at start"); return; }
    igniteStartMs_ = millis();
    igniteBaseTempF_ = temp_->grillTempF();
    flameoutSinceMs_ = 0;
    pid_.reset(temp_->grillTempF());
    enter(GrillState::IGNITING);
}

void GrillController::shutdown() {
    if (state_ == GrillState::OFF || state_ == GrillState::ERROR) return;
    out_->setAuger(false);
    out_->setIgniter(false);
    enter(GrillState::SHUTDOWN);
}

void GrillController::emergencyStop(const char* reason) {
    errorReason_ = reason;
    out_->setAuger(false);
    out_->setIgniter(false);
    // Leave the fan running — a hot firepot needs airflow to cool safely.
    out_->setFan(true);
    enter(GrillState::ERROR);
}

void GrillController::clearError() {
    if (state_ != GrillState::ERROR) return;
    // Only allow leaving ERROR once the grill is cool and the sensor is back.
    if (sensorHealthy() && (isnan(temp_->grillTempF()) == false) &&
        temp_->grillTempF() < control::SHUTDOWN_COOL_F) {
        out_->allOff();
        errorReason_ = "";
        enter(GrillState::OFF);
    }
}

bool GrillController::sensorHealthy() const {
    if (!temp_) return false;
    if (isnan(temp_->grillTempF())) return false;
    if (millis() - temp_->lastGoodGrillMs() > safety::SENSOR_STALE_MS) return false;
    return true;
}

// --- auger / fan drive -----------------------------------------------------
// On D2 (variable-speed DC) grills the auger and fan are driven continuously at
// a speed proportional to demand — this is what "Direct Drive" buys you and it
// holds temperature far tighter than pulsed feeding. On legacy relay/SSR grills
// the same demand is expressed as an on/off duty over a fixed window.

void GrillController::applyAuger(float duty) {
    curAugerDuty_ = duty;
#if DRIVE_DC_PWM
    float speed = duty;
    if (speed > 0.0f && speed < AUGER_MIN_SPEED) speed = AUGER_MIN_SPEED;
    out_->setAugerSpeed(speed);
#else
    uint32_t now = millis();
    uint32_t elapsed = now - augerWindowStartMs_;
    if (elapsed >= control::AUGER_WINDOW_MS) { augerWindowStartMs_ = now; elapsed = 0; }
    uint32_t onMs = (uint32_t)(duty * control::AUGER_WINDOW_MS);
    if (duty > 0.0f && onMs < control::AUGER_MIN_ON_MS) onMs = control::AUGER_MIN_ON_MS;
    out_->setAuger(elapsed < onMs);
#endif
}

void GrillController::applyFan(float duty) {
    curFanDuty_ = duty;
#if DRIVE_DC_PWM
    float speed = duty;
    if (speed > 0.0f && speed < FAN_MIN_SPEED) speed = FAN_MIN_SPEED;
    out_->setFanSpeed(speed);
#else
    if (duty >= 0.999f) { out_->setFan(true); return; }
    uint32_t now = millis();
    uint32_t elapsed = now - fanWindowStartMs_;
    if (elapsed >= FAN_WINDOW_MS) { fanWindowStartMs_ = now; elapsed = 0; }
    uint32_t onMs = (uint32_t)(duty * FAN_WINDOW_MS);
    out_->setFan(elapsed < onMs);
#endif
}

// --- main update -----------------------------------------------------------

void GrillController::update() {
    uint32_t now = millis();
    if (now - lastTickMs_ < control::TICK_MS) return;
    float dtS = (lastTickMs_ == 0) ? (control::TICK_MS / 1000.0f)
                                   : (now - lastTickMs_) / 1000.0f;
    lastTickMs_ = now;

    float grill = temp_ ? temp_->grillTempF() : NAN;

    // Global safety checks that apply whenever a fire could be burning.
    if (state_ == GrillState::IGNITING || state_ == GrillState::RUNNING) {
        if (!sensorHealthy()) { emergencyStop("grill temp sensor lost"); }
        else if (grill > safety::GRILL_OVERTEMP_F) { emergencyStop("over-temperature cutoff"); }
    }

    switch (state_) {
        case GrillState::OFF:      runOff();          break;
        case GrillState::IGNITING: runIgniting(dtS);  break;
        case GrillState::RUNNING:  runRunning(dtS);   break;
        case GrillState::SHUTDOWN: runShutdown();     break;
        case GrillState::ERROR:    runError();        break;
    }

    // Publish status snapshot.
    status_.state = state_;
    status_.setpointF = setpointF_;
    status_.grillTempF = grill;
    status_.augerDuty = curAugerDuty_;
    status_.augerOn = out_->auger();
    status_.igniterOn = out_->igniter();
    status_.fanOn = out_->fan();
    status_.superSmoke = superSmoke_ && setpointF_ <= pid_defaults::SUPERSMOKE_MAX_F;
    status_.lit = lit_;
    status_.secondsInState = (now - stateEnterMs_) / 1000;
    status_.errorReason = errorReason_;
}

void GrillController::runOff() {
    out_->allOff();
    curAugerDuty_ = 0.0f;
}

void GrillController::runIgniting(float dtS) {
    (void)dtS;
    uint32_t now = millis();
    uint32_t sinceStart = now - igniteStartMs_;

    applyFan(1.0f);                             // full airflow to establish the fire
    // Igniter energised, but never past its hard time cap.
    out_->setIgniter(sinceStart < control::IGNITER_MAX_MS);

#if DRIVE_DC_PWM
    // Brief reverse kick first to clear any pellet jam before priming (D2 augers
    // are reversible; this is what the stock controller does on start).
    if (sinceStart < UNJAM_MS) {
        out_->setAugerSpeed(0.8f, /*reverse=*/true);
        return;
    }
#endif
    if (sinceStart < control::PRIME_MS) {
        applyAuger(1.0f);                       // fast prime to fill the firepot (TurboTemp)
    } else {
        applyAuger(IGNITE_AUGER_DUTY);          // steady feed to build the fire
    }

    // Confirm a lit fire: temperature has risen meaningfully from the cold start.
    float grill = temp_->grillTempF();
    float base = isnan(igniteBaseTempF_) ? 80.0f : igniteBaseTempF_;
    if (!isnan(grill) && grill >= base + safety::IGNITE_RISE_F) {
        lit_ = true;
        out_->setIgniter(false);
        pid_.reset(grill);
        flameoutSinceMs_ = 0;
        enter(GrillState::RUNNING);
        return;
    }

    if (sinceStart > safety::IGNITE_TIMEOUT_S * 1000UL) {
        emergencyStop("ignition failed (no temperature rise)");
    }
}

void GrillController::runRunning(float dtS) {
    float grill = temp_->grillTempF();
    bool smoke = superSmoke_ && setpointF_ <= pid_defaults::SUPERSMOKE_MAX_F;

    float duty = pid_.compute(setpointF_, grill, dtS);
    float fanDuty = 1.0f;
    if (smoke) {
        if (duty > pid_defaults::SUPERSMOKE_MAX_DUTY) duty = pid_defaults::SUPERSMOKE_MAX_DUTY;
        fanDuty = pid_defaults::SUPERSMOKE_FAN_DUTY;
    }
    applyAuger(duty);
    applyFan(fanDuty);

    // Flameout detection: while we are asking for heat but the firepot is going
    // cold, start a timer. Sustained low temperature means the fire is out.
    uint32_t now = millis();
    if (!isnan(grill) && grill < safety::FLAMEOUT_FLOOR_F && setpointF_ > safety::FLAMEOUT_FLOOR_F) {
        if (flameoutSinceMs_ == 0) flameoutSinceMs_ = now;
        else if (now - flameoutSinceMs_ > safety::FLAMEOUT_TIMEOUT_S * 1000UL) {
            emergencyStop("flameout (firepot went cold)");
        }
    } else {
        flameoutSinceMs_ = 0;
    }
}

void GrillController::runShutdown() {
    out_->setAuger(false);
    out_->setIgniter(false);
    out_->setFan(true);                         // keep clearing smoke and cooling
    curAugerDuty_ = 0.0f;
    lit_ = false;

    uint32_t inState = millis() - stateEnterMs_;
    float grill = temp_ ? temp_->grillTempF() : NAN;
    bool cool = !isnan(grill) && grill < control::SHUTDOWN_COOL_F;
    if (cool || inState > control::SHUTDOWN_FAN_MS) {
        out_->allOff();
        enter(GrillState::OFF);
    }
}

void GrillController::runError() {
    // Auger and igniter are already off (set when we entered ERROR). Keep the
    // fan running until the firepot is cool, then stop it. State stays latched.
    out_->setAuger(false);
    out_->setIgniter(false);
    curAugerDuty_ = 0.0f;
    float grill = temp_ ? temp_->grillTempF() : NAN;
    uint32_t inState = millis() - stateEnterMs_;
    if ((!isnan(grill) && grill < control::SHUTDOWN_COOL_F) || inState > control::SHUTDOWN_FAN_MS) {
        out_->setFan(false);
    }
}
