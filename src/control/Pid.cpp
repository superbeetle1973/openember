#include "Pid.h"
#include <math.h>

void Pid::reset(float measurement) {
    integral_ = 0.0f;
    prevMeas_ = measurement;
    primed_ = true;
}

float Pid::compute(float setpoint, float measurement, float dtSeconds) {
    if (!primed_ || isnan(prevMeas_)) reset(measurement);
    if (dtSeconds <= 0.0f) dtSeconds = 0.001f;

    float error = setpoint - measurement;

    // Derivative on measurement (not error) avoids a kick when the setpoint
    // changes between recipe steps.
    float dMeas = (measurement - prevMeas_) / dtSeconds;
    prevMeas_ = measurement;

    float pTerm = kp_ * error;
    float dTerm = -kd_ * dMeas;

    // Tentative output before committing the integral, so we can decide whether
    // integrating would only push us further into saturation.
    float candidateI = integral_ + ki_ * error * dtSeconds;
    float out = pTerm + candidateI + dTerm;

    bool saturatedHigh = out > outHi_ && error > 0;
    bool saturatedLow  = out < outLo_ && error < 0;
    if (!saturatedHigh && !saturatedLow) {
        integral_ = candidateI;                 // accept integration
    }
    // Clamp the stored integral independently so it can never dominate.
    float iClamp = (outHi_ - outLo_);
    if (integral_ >  iClamp) integral_ =  iClamp;
    if (integral_ < -iClamp) integral_ = -iClamp;

    out = pTerm + integral_ + dTerm;
    if (out > outHi_) out = outHi_;
    if (out < outLo_) out = outLo_;
    return out;
}
