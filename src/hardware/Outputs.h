// Outputs.h — safe wrapper over the load outputs.
//
// Two drive models are supported (selected by DRIVE_DC_PWM in pins.h):
//   * DC variable-speed (Traeger D2): the auger and fan are PWM speed signals
//     into motor drivers; the auger has a direction line so it can reverse to
//     clear a jam. The igniter is a switched DC resistive load.
//   * Relay/SSR on-off (legacy AC grills): auger/fan are simply on or off.
//
// This class knows nothing about grill logic. It guarantees that every load is
// OFF at boot, applies output polarity in one place, and offers allOff() as a
// single fallback the safety layer can always call.
#pragma once
#include <Arduino.h>
#include "pins.h"

class Outputs {
public:
    void begin();

    // Variable-speed API (speed 0..1). In relay mode any speed > 0 == ON.
    void setAugerSpeed(float speed, bool reverse = false);
    void setFanSpeed(float speed);

    // Convenience on/off API (maps to full speed).
    void setAuger(bool on)   { setAugerSpeed(on ? 1.0f : 0.0f); }
    void setFan(bool on)     { setFanSpeed(on ? 1.0f : 0.0f); }
    void setIgniter(bool on);
    void setAux(bool on);
    void setBuzzer(bool on);

    bool  auger()      const { return augerSpeed_ > 0.0f; }
    float augerSpeed() const { return augerSpeed_; }
    bool  augerReverse() const { return augerReverse_; }
    bool  igniter()    const { return igniter_; }
    bool  fan()        const { return fanSpeed_ > 0.0f; }
    float fanSpeed()   const { return fanSpeed_; }

    // Kill everything that could sustain combustion. Safe to call any time.
    void allOff();

private:
    void writeOnOff(uint8_t pin, bool logicalOn);

    float augerSpeed_ = 0.0f;
    bool  augerReverse_ = false;
    float fanSpeed_ = 0.0f;
    bool  igniter_ = false;
    bool  aux_ = false;
};
