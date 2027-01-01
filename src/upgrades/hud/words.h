// Ours: a line of the game's text or of ours in the new HUD's letters, with the buttons' signs as shapes, so that it is smooth at any size. docs/new-hud.md, "The whole map's words".
#pragma once
#include <string>
#include <string_view>

#include "upgrades/hud/canvas.h"
#include "upgrades/hud/letters.h"

namespace msr::hud {

bool can_write(const Letters& letters, std::u16string_view line);      // the font has all of its letters, and each sign is one that is drawn here
// As Canvas::text and width_of. A sign is filled with the line's color, and what is on it has the color `on_sign`.
float write_line(Canvas& canvas, float x, float y, float capital, std::u16string_view line, const Tint& color, const Tint& on_sign, Weight weight = Weight::kMedium);
float width_of_line(Canvas& canvas, float capital, std::u16string_view line, Weight weight = Weight::kMedium);

// A name for the HUD: in capitals, and without a mark like the #G# that the game's Spanish name of the Lightning Armor ends with.
std::u32string name_in_capitals(std::u16string_view name);

}  // namespace msr::hud
