// The signs for the 3DS's buttons in the game's texts, one character each or a picture's name, and the player's own buttons in their place. docs/texts.md, "Buttons".
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace msr::text {

// The name of what the player presses for that input (game/input/inputs.h), kInputStickX for the whole Circle Pad. Not set: the signs stay.
extern std::function<std::u16string(uint64_t input)> g_button_name;

// The same as short as can be, to stand in the place of a picture. Empty: the 3DS's own picture says it right.
extern std::function<std::u16string(uint64_t input)> g_button_sign;

// In a text of ours: so many characters from here on stand for a button each, as its maker numbers them, and `g_own_sign` says what is seen of one. The game's texts have none of them.
inline constexpr char16_t kOwnSigns = 0xE000, kOwnSignsEnd = 0xE040;
extern std::function<std::u16string(int number)> g_own_sign;

bool has_button_signs(const std::u16string& text);
// A letter that the player's button has too stays as the font draws it.
std::u16string with_button_names(const std::u16string& text);
// For a line of ours: the character for the picture that the menus show for that input, or the short text that they have in its place.
std::u16string sign_in_line(uint64_t input);
// What is on a button, for a line: the character for the picture of that letter, or itself.
std::u16string as_sign(const std::u16string& said);

}  // namespace msr::text
