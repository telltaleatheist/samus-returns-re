#include "game/input/button_layout.h"

namespace msr::game {

using enum PlayerAction;

const ButtonLayout kDigitalLayout{"DIGITAL", {
    {kMove, kInputCrossX}, {kLook, kInputCrossY}, {kFire, kInputY}, {kSwitchGunMode, kInputR}, {kJump, kInputB}, {kAim, kInputL},
    {kMelee, kInputX}, {kActivateAbility, kInputA}, {kSelectAbilityLeftRight, kInputStickX}, {kSelectAbilityUpDown, kInputStickY},
    {kSwitchGun, kInputR3}, {kAimX, kInputCrossX}, {kAimY, kInputCrossY}, {kLoosingInputs, kInputPaused}, {kConvert, kInputSelect}}};

const ButtonLayout kAnalogLayout{"ANALOG", {
    {kMove, kInputStickX}, {kLook, kInputStickY}, {kFire, kInputY}, {kSwitchGunMode, kInputR}, {kJump, kInputB}, {kAim, kInputL},
    {kMelee, kInputX}, {kActivateAbility, kInputA}, {kSelectAbilityLeftRight, kInputCrossX}, {kSelectAbilityUpDown, kInputCrossY},
    {kSwitchGun, kInputR3}, {kAimX, kInputStickXFull}, {kAimY, kInputStickYFull}, {kLoosingInputs, kInputPaused}, {kConvert, kInputSelect}}};

std::vector<PlayerAction> ButtonLayout::actions_of(uint64_t input) const {
    std::vector<PlayerAction> all;
    for (const Row& row : rows)
        if ((input & ~uint64_t{row.inputs}) == 0) all.push_back(row.action);
    return all;
}

}  // namespace msr::game
