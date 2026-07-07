#include "TempSensor.h"
#include <math.h>

const uint8_t TempSensor::probePins_[PROBE_COUNT] = {
    PIN_PROBE_1,
#if PROBE_COUNT > 1
    PIN_PROBE_2,
#endif
};

TempSensor::TempSensor(float rNominal, float rRef)
    : rtd_(PIN_RTD_CS, PIN_SPI_MOSI, PIN_SPI_MISO, PIN_SPI_SCK),
      rNominal_(rNominal), rRef_(rRef) {
    for (uint8_t i = 0; i < PROBE_COUNT; i++) probeF_[i] = NAN;
}

void TempSensor::begin() {
    rtd_.begin(MAX31865_3WIRE); // change to _2WIRE / _4WIRE to match your RTD
    analogReadResolution(12);   // 0..4095
    // 11 dB attenuation gives a usable range up to ~3.1 V on the ESP32 ADC.
    analogSetPinAttenuation(PIN_PROBE_1, ADC_11db);
#if PROBE_COUNT > 1
    analogSetPinAttenuation(PIN_PROBE_2, ADC_11db);
#endif
}

void TempSensor::update() {
    uint16_t rtdRaw = rtd_.readRTD();
    rtdFault_ = rtd_.readFault();
    if (rtdFault_) {
        rtd_.clearFault();
        grillF_ = NAN;
    } else {
        float ratio = rtdRaw / 32768.0f;
        float resistance = ratio * rRef_;
        float c = rtd_.temperature(rNominal_, rRef_); // Callendar–Van Dusen
        (void)resistance;
        grillF_ = c * 9.0f / 5.0f + 32.0f + grillOffsetF_;
        lastGrillMs_ = millis();
    }

    for (uint8_t i = 0; i < PROBE_COUNT; i++) {
        probeF_[i] = readProbeF(i);
    }
}

float TempSensor::readProbeF(uint8_t idx) {
    // Average a handful of samples to tame ADC noise.
    uint32_t acc = 0;
    const int N = 8;
    for (int i = 0; i < N; i++) acc += analogRead(probePins_[idx]);
    float raw = acc / (float)N;

    // Open circuit reads near full-scale (pulled to 3V3 through the divider).
    if (raw >= 4085.0f || raw <= 8.0f) return NAN;

    const ProbeConfig& p = probeCfg_[idx];
    // Divider: 3V3 -- Rseries -- (node=ADC) -- thermistor -- GND
    // Vadc/Vref = Rtherm / (Rseries + Rtherm)  =>  Rtherm = Rs * ratio/(1-ratio)
    float ratio = raw / 4095.0f;
    if (ratio >= 0.999f) return NAN;
    float rTherm = p.seriesResistor * (ratio / (1.0f - ratio));

    // Beta model: 1/T = 1/T0 + (1/B) ln(R/R0)
    float steinhart = logf(rTherm / p.nominalR) / p.betaCoeff;
    steinhart += 1.0f / (p.nominalTempC + 273.15f);
    float tempC = 1.0f / steinhart - 273.15f;
    return tempC * 9.0f / 5.0f + 32.0f + p.offsetF;
}

float TempSensor::probeTempF(uint8_t idx) const {
    if (idx >= PROBE_COUNT) return NAN;
    return probeF_[idx];
}

bool TempSensor::probeConnected(uint8_t idx) const {
    if (idx >= PROBE_COUNT) return false;
    return !isnan(probeF_[idx]);
}
