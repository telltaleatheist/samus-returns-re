#include "game/menus/hud.h"

#include "game/menus/widget_call.h"
#include "game/reflection/declare.h"
#include "game/world/component.h"

namespace msr::game {

constinit CClass CHUD::s_class = a_class<CHUD, CDisplayObjectContainer>("CHUD");

CallAnswer CHUD::call(uint32_t name, const CallArguments* arguments) {
    const char* letters;
    switch (name) {
        case "UnlockEnabled"_name: case "UpdateAbilitySelector"_name: case "UpdateDNACounter"_name: case "UpdateSecondaryGunsInfo"_name:
        case "UpdateWeaponsSelector"_name: case "OnPlayerDead"_name: case "OnPlayerRevived"_name: case "UpdatePlayerMaxEnergy"_name:
        case "OnContinuousDamageStart"_name: case "OnContinuousDamageEnd"_name: case "ResetContinuousDamage"_name: letters = ""; break;
        case "LockEnabled"_name: case "UpdatePlayerEnergy"_name: case "UpdatePlayerSpecialEnergy"_name: letters = "b"; break;
        case "StartImpactDamageAnimation"_name: letters = "f"; break;
        default: return CDisplayObjectContainer::call(name, arguments);
    }
    if (!arguments) return WhatIsOnTop{};
    if (arguments->are(letters)) log_once("Scripts call the HUD's functions, which do nothing yet");
    return NoAnswer{};
}

}  // namespace msr::game
