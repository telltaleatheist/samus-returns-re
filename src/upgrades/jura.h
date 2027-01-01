// Ours: the outlines of the free font Jura, which is in the program. docs/texts.md, "Letters that the game never had".
#pragma once
#include <cstdint>
#include <vector>

namespace msr {

// A letter as it is seen, without anything empty around it, in the font's own units. Width 0: nothing is seen, or Jura hasn't got it.
struct JuraBox {
    int width = 0, height = 0;
};
JuraBox jura_box(char16_t which);

struct JuraPicture {
    int width = 0, height = 0;
    std::vector<uint8_t> covered;   // row by row from the top
};
// `across` and `down`: pixels for each unit.
JuraPicture draw_jura(char16_t which, float across, float down);

}  // namespace msr
