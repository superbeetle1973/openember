#include "recipe/RecipeEngine.h"
#include <string.h>
#include <math.h>

const char* cookStateName(CookState s) {
    switch (s) {
        case CookState::IDLE:      return "IDLE";
        case CookState::RUNNING:   return "RUNNING";
        case CookState::PAUSED:    return "PAUSED";
        case CookState::KEEP_WARM: return "KEEP_WARM";
        case CookState::COMPLETE:  return "COMPLETE";
    }
    return "?";
}

void RecipeEngine::begin(GrillController* grill, TempSensor* temp, Storage* store) {
    grill_ = grill;
    temp_ = temp;
    store_ = store;
    state_ = CookState::IDLE;
}

bool RecipeEngine::load(const Recipe& r) {
    if (!r.valid()) return false;
    recipe_ = r;
    loaded_ = true;
    stepIdx_ = 0;
    state_ = CookState::IDLE;
    refreshStatus();
    return true;
}

bool RecipeEngine::beginCook() {
    if (!loaded_) return false;
    grill_->start();            // ignite if not already lit
    enterStep(0);
    return true;
}

void RecipeEngine::stop() {
    // Detach from the grill but leave the fire burning under manual control,
    // exactly like tapping STOP on a Make Now cook.
    if (state_ == CookState::RUNNING || state_ == CookState::KEEP_WARM) {
        state_ = CookState::PAUSED;
        persist();
        refreshStatus();
    }
}

bool RecipeEngine::resume() {
    if (state_ != CookState::PAUSED || !loaded_) return false;
    grill_->start();
    enterStep(stepIdx_);
    return true;
}

void RecipeEngine::nextStep() {
    if (state_ != CookState::RUNNING) return;
    if (stepIdx_ + 1 >= recipe_.stepCount) { finish(); return; }
    enterStep(stepIdx_ + 1);
}

void RecipeEngine::cancel() {
    state_ = CookState::IDLE;
    loaded_ = false;
    if (store_) store_->clearResume();
    grill_->shutdown();
    refreshStatus();
}

void RecipeEngine::enterStep(uint8_t idx) {
    stepIdx_ = idx;
    stepStartMs_ = millis();
    state_ = CookState::RUNNING;
    const RecipeStep& st = recipe_.steps[idx];
    grill_->setSetpoint(st.setpointF);
    grill_->setSuperSmoke(st.superSmoke);
    persist();
    refreshStatus();
}

bool RecipeEngine::stepConditionMet(const RecipeStep& st) {
    switch (st.advType) {
        case AdvanceType::TIME:
            return (millis() - stepStartMs_) >= (uint32_t)st.seconds * 1000UL;
        case AdvanceType::PROBE: {
            float p = temp_->probeTempF(st.probeIndex);
            return !isnan(p) && p >= st.targetF;
        }
        case AdvanceType::GRILL: {
            float g = temp_->grillTempF();
            return !isnan(g) && g >= st.targetF;
        }
        case AdvanceType::MANUAL:
        default:
            return false;   // only nextStep() advances a manual step
    }
}

void RecipeEngine::finish() {
    if (recipe_.keepWarm) {
        state_ = CookState::KEEP_WARM;
        grill_->setSuperSmoke(false);
        grill_->setSetpoint(KEEP_WARM_F);
    } else {
        state_ = CookState::COMPLETE;
        grill_->shutdown();
    }
    if (store_) store_->clearResume();
    refreshStatus();
}

void RecipeEngine::update() {
    if (!grill_) return;

    if (state_ == CookState::RUNNING) {
        const RecipeStep& st = recipe_.steps[stepIdx_];
        // Re-assert the step's setpoint every tick: while a cook is running the
        // recipe owns the grill, so any stray manual change is overridden.
        grill_->setSetpoint(st.setpointF);
        grill_->setSuperSmoke(st.superSmoke);

        // If the grill faulted out from under us, stop driving the cook.
        if (grill_->status().state == GrillState::ERROR) {
            state_ = CookState::PAUSED;
            persist();
        } else if (stepConditionMet(st)) {
            if (stepIdx_ + 1 >= recipe_.stepCount) finish();
            else enterStep(stepIdx_ + 1);
        }
    } else if (state_ == CookState::KEEP_WARM) {
        grill_->setSetpoint(KEEP_WARM_F);
    }
    refreshStatus();
}

void RecipeEngine::persist() {
    if (!store_) return;
    ResumeState rs;
    rs.active = (state_ == CookState::RUNNING || state_ == CookState::PAUSED);
    strncpy(rs.recipeId, recipe_.id, sizeof(rs.recipeId) - 1);
    rs.stepIndex = stepIdx_;
    rs.paused = (state_ == CookState::PAUSED);
    if (rs.active) store_->saveResume(rs);
    else store_->clearResume();
}

bool RecipeEngine::restoreFromStorage() {
    if (!store_) return false;
    ResumeState rs;
    if (!store_->loadResume(rs) || !rs.active) return false;
    Recipe r;
    if (!store_->loadRecipe(rs.recipeId, r)) { store_->clearResume(); return false; }
    if (rs.stepIndex >= r.stepCount) { store_->clearResume(); return false; }
    recipe_ = r;
    loaded_ = true;
    stepIdx_ = rs.stepIndex;
    // Come back PAUSED so the user must confirm re-lighting a cold grill.
    state_ = CookState::PAUSED;
    refreshStatus();
    return true;
}

void RecipeEngine::refreshStatus() {
    status_.state = state_;
    strncpy(status_.recipeName, recipe_.name, sizeof(status_.recipeName) - 1);
    status_.stepCount = recipe_.stepCount;
    status_.percentComplete = recipe_.stepCount
        ? (uint8_t)((uint16_t)stepIdx_ * 100 / recipe_.stepCount) : 0;

    if (!loaded_ || state_ == CookState::IDLE) {
        status_.stepName[0] = '\0';
        status_.stepIndex = 0;
        return;
    }

    status_.stepIndex = stepIdx_;
    const RecipeStep& st = recipe_.steps[stepIdx_];
    strncpy(status_.stepName, st.name, sizeof(status_.stepName) - 1);
    status_.stepSetpointF = st.setpointF;
    status_.stepSuperSmoke = st.superSmoke;
    status_.advanceType = advanceTypeName(st.advType);
    status_.probeIndex = st.probeIndex;
    status_.probeTargetF = st.targetF;

    uint32_t elapsedS = (millis() - stepStartMs_) / 1000;
    status_.stepElapsedS = elapsedS;
    status_.stepRemainingS = 0;
    status_.stepProgress = 0;

    if (state_ != CookState::RUNNING) return;
    switch (st.advType) {
        case AdvanceType::TIME:
            status_.stepRemainingS = (st.seconds > elapsedS) ? (st.seconds - elapsedS) : 0;
            status_.stepProgress = st.seconds ? min(1.0f, (float)elapsedS / st.seconds) : 1.0f;
            break;
        case AdvanceType::PROBE: {
            float p = temp_->probeTempF(st.probeIndex);
            if (!isnan(p) && st.targetF > 0) status_.stepProgress = min(1.0f, p / st.targetF);
            break;
        }
        case AdvanceType::GRILL: {
            float g = temp_->grillTempF();
            if (!isnan(g) && st.targetF > 0) status_.stepProgress = min(1.0f, g / st.targetF);
            break;
        }
        default: break;
    }
}
