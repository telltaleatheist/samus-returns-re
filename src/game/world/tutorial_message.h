// The message that teaches the player something, as it is asked for by its number; menus/tutorial_window.h shows it. docs/tutorials.md
#pragma once
#include <cstdint>
#include <span>

#include "game/input/button_layout.h"

namespace msr::game {

enum class TutorialMessage : int32_t {
    kNone = 0,
    kMissile = 1,
    kAiming = 2,
    kAimingHeld = 3,                                 // the aim's button is held already
    kMissileAiming = 4,
    kMelee = 5,                                      // these two are asked for by scripts and a boss
    kMeleeAgain = 6,
};
extern TutorialMessage g_tutorial_message;           // ours alone: the one that was asked for last

// Both are asked anew at each step. The window fades one out before the next comes.
void show_tutorial_message(TutorialMessage message);   // asks 0x0048C004
void drop_tutorial_message(bool also_waiting = true);   // asks 0x00496658
void forget_tutorial_message();                      // at once, without a fade. Asks 0x00492430

// Ours: what the player is to press for it, whatever the text says. The game's texts have a sign for a button of the 3DS there.
std::span<const PlayerAction> actions_taught(TutorialMessage message);

}  // namespace msr::game
