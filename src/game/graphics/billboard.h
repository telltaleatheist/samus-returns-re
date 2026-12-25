// One small picture that is turned to the front. docs/shots.md, "The picture of a shot".
#pragma once
#include <cstdint>

#include "game/math/vector3.h"

namespace msr::game {

struct Billboard {
    static constexpr uint32_t k3dsSize = 0x24;

    Vector3 m_at{0, 0, 0};              // +0x00
    float m_color[4] = {1, 1, 1, 1};    // +0x0C
    uint8_t m_column = 0;               // +0x1C, which part of the texture
    uint8_t m_row = 0;                  // +0x1D
    int8_t m_across = 0;                // +0x1E, half as wide as it is; below 0: mirrored. Nothing is seen of one with a 0
    int8_t m_up = 0;                    // +0x1F
    uint8_t m_turn = 0;                 // +0x20, 256 is once round
};

}  // namespace msr::game
