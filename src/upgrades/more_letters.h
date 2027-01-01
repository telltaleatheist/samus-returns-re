// Ours: draws a letter that the game's fonts haven't got as those would have it, from the free font Jura. docs/texts.md, "Letters that the game never had".
#pragma once
#include "game/text/more_letters.h"

namespace msr {

bool draw_more_letter(char16_t which, const text::LetterLike& like, text::DrawnLetter* out);   // false: Jura hasn't got it

}  // namespace msr
