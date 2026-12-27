// What becomes electric along the path of a creature that electrifies the ground: from the path 65 up, all along. docs/attacks.md, "The moheek's electricity".
#pragma once
#include <cstdint>

#include "game/collision/shape.h"
#include "game/world/ground_path.h"

namespace msr::game {

struct ElectricArea {
    static constexpr uint32_t k3dsSize = 0x34;
    Polygon m_outline;                               // +0x00
    uint32_t m_surface = 0;                          // +0x30, so many of its corners are along the path, the first ones
};

// Around the whole path, and past an open end by as much as the creature is wide to one side. In 0x005A3060
void find_electric_area(const GroundPath& path, float half_side, ElectricArea& area);

}  // namespace msr::game
