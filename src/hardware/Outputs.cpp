#include "Outputs.h"

static inline uint32_t dutyMax() { return (1u << PWM_RES_BITS) - 1u; }

void Outputs::writeOnOff(uint8_t pin, bool logicalOn) {
#if RELAY_ACTIVE_LOW
    digitalWrite(pin, logicalOn ? LOW : HIGH);
#else
    digitalWrite(pin, logicalOn ? HIGH : LOW);
#endif
}

void Outputs::begin() {
    pinMode(PIN_IGNITER, OUTPUT);
    pinMode(PIN_AUX, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);

#if DRIVE_DC_PWM
    pinMode(PIN_AUGER_DIR, OUTPUT);
    digitalWrite(PIN_AUGER_DIR, LOW);             // forward = feed
    ledcSetup(PWM_CH_AUGER, PWM_FREQ_HZ, PWM_RES_BITS);
    ledcSetup(PWM_CH_FAN,   PWM_FREQ_HZ, PWM_RES_BITS);
    ledcAttachPin(PIN_AUGER, PWM_CH_AUGER);
    ledcAttachPin(PIN_FAN,   PWM_CH_FAN);
#else
    pinMode(PIN_AUGER, OUTPUT);
    pinMode(PIN_FAN, OUTPUT);
#endif
    allOff();
}

void Outputs::setAugerSpeed(float speed, bool reverse) {
    if (speed < 0) speed = 0;
    if (speed > 1) speed = 1;
    augerSpeed_ = speed;
    augerReverse_ = reverse;
#if DRIVE_DC_PWM
    digitalWrite(PIN_AUGER_DIR, reverse ? HIGH : LOW);
    ledcWrite(PWM_CH_AUGER, (uint32_t)(speed * dutyMax()));
#else
    writeOnOff(PIN_AUGER, speed > 0.0f);          // relay grills: on/off only
#endif
}

void Outputs::setFanSpeed(float speed) {
    if (speed < 0) speed = 0;
    if (speed > 1) speed = 1;
    fanSpeed_ = speed;
#if DRIVE_DC_PWM
    ledcWrite(PWM_CH_FAN, (uint32_t)(speed * dutyMax()));
#else
    writeOnOff(PIN_FAN, speed > 0.0f);
#endif
}

void Outputs::setIgniter(bool on) { igniter_ = on; writeOnOff(PIN_IGNITER, on); }
void Outputs::setAux(bool on)     { aux_ = on;     writeOnOff(PIN_AUX, on); }

void Outputs::setBuzzer(bool on) {
    digitalWrite(PIN_BUZZER, on ? HIGH : LOW);    // plain active-high device
}

void Outputs::allOff() {
    setAugerSpeed(0.0f);
    setIgniter(false);
    setFanSpeed(0.0f);
    setAux(false);
}
