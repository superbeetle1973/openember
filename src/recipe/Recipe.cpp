#include "recipe/Recipe.h"
#include <string.h>

const char* advanceTypeName(AdvanceType t) {
    switch (t) {
        case AdvanceType::TIME:   return "time";
        case AdvanceType::PROBE:  return "probe";
        case AdvanceType::GRILL:  return "grill";
        case AdvanceType::MANUAL: return "manual";
    }
    return "manual";
}

AdvanceType advanceTypeFromName(const char* s) {
    if (!s) return AdvanceType::MANUAL;
    if (!strcmp(s, "time"))  return AdvanceType::TIME;
    if (!strcmp(s, "probe")) return AdvanceType::PROBE;
    if (!strcmp(s, "grill")) return AdvanceType::GRILL;
    return AdvanceType::MANUAL;
}

static void copyStr(char* dst, size_t cap, const char* src) {
    if (!src) { dst[0] = '\0'; return; }
    strncpy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

bool Recipe::fromJson(JsonObjectConst obj) {
    *this = Recipe{}; // reset to defaults

    const char* rid = obj["id"] | "";
    if (rid[0] == '\0') return false;
    copyStr(id, sizeof(id), rid);
    copyStr(name, sizeof(name), obj["name"] | rid);
    copyStr(author, sizeof(author), obj["author"] | "");
    keepWarm = obj["keepWarm"] | true;

    JsonArrayConst steps = obj["steps"];
    if (steps.isNull() || steps.size() == 0) return false;
    if (steps.size() > RECIPE_MAX_STEPS) return false;

    uint8_t i = 0;
    for (JsonObjectConst s : steps) {
        RecipeStep& st = this->steps[i];
        copyStr(st.name, sizeof(st.name), s["name"] | "Step");
        st.setpointF  = s["setpointF"] | 180.0f;
        st.superSmoke = s["superSmoke"] | false;

        JsonObjectConst adv = s["advance"];
        st.advType    = advanceTypeFromName(adv["type"] | "manual");
        st.seconds    = adv["seconds"] | 0UL;
        st.probeIndex = adv["probe"] | 0;
        st.targetF    = adv["targetF"] | 0.0f;
        i++;
    }
    stepCount = i;
    return valid();
}

void Recipe::toJson(JsonObject obj) const {
    obj["id"] = id;
    obj["name"] = name;
    obj["author"] = author;
    obj["keepWarm"] = keepWarm;
    JsonArray arr = obj["steps"].to<JsonArray>();
    for (uint8_t i = 0; i < stepCount; i++) {
        const RecipeStep& st = steps[i];
        JsonObject so = arr.add<JsonObject>();
        so["name"] = st.name;
        so["setpointF"] = st.setpointF;
        so["superSmoke"] = st.superSmoke;
        JsonObject adv = so["advance"].to<JsonObject>();
        adv["type"] = advanceTypeName(st.advType);
        if (st.advType == AdvanceType::TIME)  adv["seconds"] = st.seconds;
        if (st.advType == AdvanceType::PROBE) { adv["probe"] = st.probeIndex; adv["targetF"] = st.targetF; }
        if (st.advType == AdvanceType::GRILL) adv["targetF"] = st.targetF;
    }
}
