#pragma once
#include <cstdint>

#include "game/collision/shape.h"

namespace msr::game {

// How high the wall is that an edge of it belongs to, with the steep ones before and after it, over where it stands; `foot`: the height of who asks. 0 without level
// ground at its end. A part of 0x005ADA64
float wall_height(const Polygon& polygon, uint32_t number, float foot);

}  // namespace msr::game
