// The signs for the 3DS's buttons in the game's texts, one character each, and the player's own buttons in their place. docs/texts.md, "Buttons".
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace msr::text {

// The name of what the player presses for that input (game/input/inputs.h), kInputStickX for the whole Circle Pad. Not set: the signs stay.
extern std::function<std::u16string(uint64_t input)> g_button_name;

std::u16string with_button_names(const std::u16string& text);

}  // namespace msr::text
