#pragma once
#include <cstdint>

namespace msr::sound {

enum Group : uint32_t { kEffects = 0, kMusic = 1, kCaptions = 2, kMenus = 4, kSurroundings = 5, kGroups = 6 };   // nobody was found who asks for 3

}  // namespace msr::sound
