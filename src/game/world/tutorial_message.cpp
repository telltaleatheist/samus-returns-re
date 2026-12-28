#include "game/world/tutorial_message.h"

#include "game/menus/tutorial_window.h"

namespace msr::game {

TutorialMessage g_tutorial_message = TutorialMessage::kNone;

void show_tutorial_message(TutorialMessage message) {
    g_tutorial_message = message;
    if (g_tutorial_window) g_tutorial_window->show(message);
}

void drop_tutorial_message(bool also_waiting) {
    g_tutorial_message = TutorialMessage::kNone;
    if (g_tutorial_window) g_tutorial_window->drop(also_waiting);
}

void forget_tutorial_message() {
    g_tutorial_message = TutorialMessage::kNone;
    if (g_tutorial_window) g_tutorial_window->forget(true);
}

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
