// Ours: letters that the game's fonts haven't got and a table of the player's own asks for, drawn into the copy of the fonts' texture. docs/texts.md, "Letters that the game never had".
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace msr::text {

// What the letters of a font are like, by its H, in its texture's pixels.
struct LetterLike {
    float capital = 0, stem = 0;       // how high it is, and how thick what stands upright in it
};

struct DrawnLetter {
    int width = 0, height = 0;         // 0: nothing is seen of it, as of a space
    int left = 0, top = 0;             // from the pen on the line: to the right, and upwards to its highest row
    int advance = 0;
    std::vector<uint8_t> covered;      // how much each pixel is, row by row
};

inline std::u16string g_more_letters;  // those that are asked for, whether a font has them or not. Empty: every font is as it was
inline std::function<bool(char16_t which, const LetterLike& like, DrawnLetter* out)> g_draw_letter;   // false: it hasn't got that one either
inline std::function<void(const std::u16string& letters)> g_letters_lacking;   // told once, of those that no font has

}  // namespace msr::text
