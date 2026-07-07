// TempSensor.h — grill RTD (via MAX31865) plus NTC meat probes (via ADC).
//
// Readings are exposed in Fahrenheit. A reading of NAN means "no valid sensor"
// (open circuit, short, or out of physical range); callers must treat NAN as a
// fault, never as a number.
#pragma once
#include <Arduino.h>
#include <Adafruit_MAX31865.h>
#include "pins.h"

struct ProbeConfig {
    // Steinhart–Hart / beta-model parameters for a typical 100k food probe.
    float seriesResistor = 100000.0f; // divider resistor to 3V3 (ohms)
    float nominalR       = 100000.0f; // thermistor R at nominalTempC (ohms)
    float nominalTempC   = 25.0f;
    float betaCoeff      = 3950.0f;
    float offsetF        = 0.0f;      // per-probe calibration trim
};

class TempSensor {
public:
    // rNominal/rRef are the RTD nominal and reference resistances. For a PT1000
    // amplifier board the standard values are 1000.0 / 4300.0.
    explicit TempSensor(float rNominal = 1000.0f, float rRef = 4300.0f);

    void begin();
    void update();                       // sample all channels; call each tick

    float grillTempF() const { return grillF_; }   // NAN on fault
    float probeTempF(uint8_t idx) const;           // NAN if unplugged/fault
    bool  probeConnected(uint8_t idx) const;

    uint8_t rtdFault() const { return rtdFault_; } // MAX31865 fault bits, 0 = ok
    uint32_t lastGoodGrillMs() const { return lastGrillMs_; }

    void setGrillOffsetF(float f) { grillOffsetF_ = f; }
    ProbeConfig& probe(uint8_t idx) { return probeCfg_[idx]; }

private:
    float readProbeF(uint8_t idx);

    Adafruit_MAX31865 rtd_;
    float rNominal_, rRef_;
    float grillF_ = NAN;
    float grillOffsetF_ = 0.0f;
    uint8_t rtdFault_ = 0;
    uint32_t lastGrillMs_ = 0;

    float probeF_[PROBE_COUNT];
    ProbeConfig probeCfg_[PROBE_COUNT];
    static const uint8_t probePins_[PROBE_COUNT];
};
