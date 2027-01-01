// Ours: the texture with the letters of the game's fonts, drawn many times as fine. docs/texts.md, "Sharp letters".
#pragma once
#include <atomic>
#include <cstdint>
#include <vector>

namespace msr {

// Where one letter is in the texture, in its pixels, with what is empty around it.
struct SheetLetter {
    char16_t which;
    int x, y, width, height;
};

struct LetterSheet {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;                       // by rows from the top
    std::vector<std::vector<SheetLetter>> fonts;     // each font's own. All have an H
};

// Whether A has a flat top, and w and W round feet, as in the game's fonts. Otherwise they are Jura's, with slanted lines.
inline bool g_letters_like_games = true;

// So many sizes the finer one has, each half the one before, so that it can be read at the 3DS's own size too.
int sharp_sheet_sizes(int times);

// The same texture with `times` by `times` pixels for each: every letter that Jura has and every button's sign drawn anew, in the same place and as large. What is left is as it was, only larger.
// All sizes, one after the other. Empty if `stop` was set on the way.
std::vector<uint8_t> draw_sharp_sheet(const LetterSheet& from, int times, const std::atomic<bool>* stop = nullptr);

}  // namespace msr
