// Recipe.h — the programmable multi-step cook model (the "Make Now" analogue).
//
// A recipe is an ordered list of steps. Each step sets a grill temperature (and
// optionally Super Smoke) and defines the condition that advances the cook to
// the next step: a timer, a meat-probe target, a grill-temperature target, or a
// manual tap. When the last step's condition is met the grill either drops to
// Keep Warm (165°F) or shuts down.
//
// Fixed-size storage (no heap) keeps this safe to use on the control core.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

static constexpr uint8_t RECIPE_MAX_STEPS = 16;

enum class AdvanceType : uint8_t {
    TIME,    // advance after `seconds` elapsed in this step
    PROBE,   // advance when meat probe `probeIndex` reaches `targetF`
    GRILL,   // advance when grill temperature reaches `targetF`
    MANUAL   // advance only when the user taps "Next"
};

struct RecipeStep {
    char        name[32]     = {0};
    float       setpointF    = 180.0f;
    bool        superSmoke   = false;
    AdvanceType advType      = AdvanceType::MANUAL;
    uint32_t    seconds      = 0;    // TIME
    uint8_t     probeIndex   = 0;    // PROBE
    float       targetF      = 0.0f; // PROBE / GRILL
};

struct Recipe {
    char      id[40]   = {0};
    char      name[48] = {0};
    char      author[40] = {0};
    bool      keepWarm = true;
    uint8_t   stepCount = 0;
    RecipeStep steps[RECIPE_MAX_STEPS];

    bool valid() const { return stepCount > 0 && id[0] != '\0'; }

    // Parse from a JSON document. Returns false (and leaves *this cleared) if the
    // document is missing required fields or exceeds RECIPE_MAX_STEPS.
    bool fromJson(JsonObjectConst obj);
    void toJson(JsonObject obj) const;
};

const char* advanceTypeName(AdvanceType t);
AdvanceType advanceTypeFromName(const char* s);
