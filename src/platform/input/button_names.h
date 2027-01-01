// What the player presses for one of the console's buttons, in words: of the gamepad that plays, or else of the keyboard. docs/config.md, "Controls".
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <string>

#include "platform/input/controls.h"
#include "platform/text/strings.h"

namespace msr {

// For an input of game/input/inputs.h: a button, a side of the D-pad, or kInputStickX for the whole Circle Pad. The first that the settings give it.
// `gamepad`: null when none plays. A gamepad that has nothing for it leaves it to the keyboard.
// The four signs of a PlayStation gamepad are characters of ours once the menus' font has them (game/text/button_shapes.h), in both.
std::string button_name(uint64_t input, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings);
std::string button_name(Control control, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings);

// The same as short as can be, to stand where the game has a small picture of the button: LB, LShift, Esc. Empty: the console's own picture says it right.
std::string button_sign(uint64_t input, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings);
// For one of ours, which no button of the console was for: never empty.
std::string button_sign(Control control, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings);

// A gamepad's own button, by its name in the settings: as it is called on that gamepad, always in words.
std::string printed_name(SDL_Gamepad* gamepad, const std::string& button, const Strings& strings);

}  // namespace msr
