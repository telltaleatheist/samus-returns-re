#include "game/world/tutorial_message.h"

namespace msr::game {

TutorialMessage g_tutorial_message = TutorialMessage::kNone;

void show_tutorial_message(TutorialMessage message) { g_tutorial_message = message; }
void drop_tutorial_message() { g_tutorial_message = TutorialMessage::kNone; }

std::span<const PlayerAction> actions_taught(TutorialMessage message) {
    using enum PlayerAction;
    static constexpr PlayerAction kMissiles[] = {kSwitchGunMode, kFire}, kAims[] = {kAim}, kTurns[] = {kAimX, kAimY}, kAll[] = {kAim, kAimX, kAimY, kFire}, kStrikes[] = {kMelee};
    switch (message) {
        case TutorialMessage::kMissile: return kMissiles;
        case TutorialMessage::kAiming: return kAims;
        case TutorialMessage::kAimingHeld: return kTurns;
        case TutorialMessage::kMissileAiming: return kAll;
        case TutorialMessage::kMelee: case TutorialMessage::kMeleeAgain: return kStrikes;
        case TutorialMessage::kNone: break;
    }
    return {};
}

}  // namespace msr::game
