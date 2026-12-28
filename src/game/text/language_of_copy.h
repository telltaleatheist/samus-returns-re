// The language that the game goes on in, when the player's copy can't show the one that was asked for. docs/texts.md, "A language without its fonts".
#pragma once
#include <functional>

namespace msr::text {

// Told once, when another language is taken than the one asked for.
extern std::function<void(int asked, int taken)> g_language_changed;

// Once the menus' script has named its fonts. The language stays if its fonts and its texts are in the copy; else it is English, or the first that has both. When none has, it stays too.
// FIX (A): the original takes the console's language as it is (0x0011F844, 0x0010D6F4).
void take_language_of_copy();

}  // namespace msr::text
