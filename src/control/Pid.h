// Pid.h — a small, well-behaved PID controller with anti-windup.
//
// Output is a normalised duty in [0, 1] (fraction of the auger window to feed
// pellets). Integral accumulation is clamped and frozen while the output is
// saturated so we don't wind up during long preheats.
#pragma once
#include <Arduino.h>

class Pid {
public:
    void setGains(float kp, float ki, float kd) { kp_ = kp; ki_ = ki; kd_ = kd; }
    void setOutputLimits(float lo, float hi)    { outLo_ = lo; outHi_ = hi; }
    void reset(float measurement);

    // dtSeconds is the elapsed time since the previous compute() call.
    float compute(float setpoint, float measurement, float dtSeconds);

    float integral() const { return integral_; }

private:
    float kp_ = 0, ki_ = 0, kd_ = 0;
    float outLo_ = 0.0f, outHi_ = 1.0f;
    float integral_ = 0.0f;
    float prevMeas_ = NAN;
    bool  primed_ = false;
};
