// RecipeEngine.h — sequences a Recipe's steps over the GrillController.
//
// This is the "Make Now" behaviour:
//   * loads a recipe and drives the grill through each step automatically,
//   * advances on the step's condition (timer / probe / grill temp / manual),
//   * re-asserts the step's setpoint each tick so manual changes are ignored
//     while a cook is running (matching the stock app's locked controls),
//   * drops to Keep Warm (165°F) when the recipe finishes, or shuts down,
//   * supports Stop (back to manual) and Resume from the saved step,
//   * persists progress so a power blip doesn't lose your place.
#pragma once
#include <Arduino.h>
#include "recipe/Recipe.h"
#include "control/GrillController.h"
#include "hardware/TempSensor.h"
#include "storage/Storage.h"

enum class CookState : uint8_t {
    IDLE,       // no recipe running
    RUNNING,    // actively cooking a step
    PAUSED,     // stopped by the user; grill back under manual control
    KEEP_WARM,  // recipe finished, holding at 165°F
    COMPLETE    // recipe finished and grill shut down (keepWarm == false)
};

const char* cookStateName(CookState s);

struct CookStatus {
    CookState state = CookState::IDLE;
    char      recipeName[48] = {0};
    uint8_t   stepIndex = 0;
    uint8_t   stepCount = 0;
    char      stepName[32] = {0};
    float     stepSetpointF = 0;
    bool      stepSuperSmoke = false;
    const char* advanceType = "manual";
    // Progress toward advancing the current step (0..1), best-effort.
    float     stepProgress = 0;
    uint32_t  stepElapsedS = 0;
    uint32_t  stepRemainingS = 0;   // for TIME steps
    float     probeTargetF = 0;     // for PROBE steps
    uint8_t   probeIndex = 0;
    uint8_t   percentComplete = 0;  // completed steps / total, like the app dots
};

class RecipeEngine {
public:
    void begin(GrillController* grill, TempSensor* temp, Storage* store);

    bool load(const Recipe& r);     // stage a recipe (does not start cooking)
    bool beginCook();               // "MAKE NOW / BEGIN COOK"
    void stop();                    // "STOP" -> PAUSED, grill returns to manual
    bool resume();                  // "START" from the pinned widget
    void nextStep();                // manual advance / skip current step
    void cancel();                  // abandon the cook entirely (shutdown)

    // Restore an interrupted cook after a reboot (called once at boot).
    bool restoreFromStorage();

    void update();                  // call every loop

    const CookStatus& status() const { return status_; }
    const Recipe& recipe() const { return recipe_; }
    bool hasRecipe() const { return loaded_; }

private:
    void enterStep(uint8_t idx);
    bool stepConditionMet(const RecipeStep& st);
    void finish();
    void persist();
    void refreshStatus();

    GrillController* grill_ = nullptr;
    TempSensor* temp_ = nullptr;
    Storage* store_ = nullptr;

    Recipe recipe_;
    bool loaded_ = false;
    CookState state_ = CookState::IDLE;
    uint8_t stepIdx_ = 0;
    uint32_t stepStartMs_ = 0;
    CookStatus status_;
};
