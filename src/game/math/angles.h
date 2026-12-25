// Angles in radians.
#pragma once
#include <bit>
#include <cmath>
#include <cstdint>

#include "crt/arm_float.h"
#include "game/math/vector3.h"

namespace msr {

// The same angle, more than -half and at most half a turn. Inline in 0x001C42F8
inline float within_half_turn(float angle) {
    constexpr float kTurn = 0x1.921fb6p+2f, kHalf = 0x1.921fb6p+1f, kPerRadian = 0x1.45f306p-3f;
    const float turns = std::floor(crt::canonical(angle * kPerRadian));                  // 0x001FE6B8
    angle = crt::canonical(angle - crt::canonical(turns * kTurn));
    return angle > kHalf ? crt::canonical(angle - kTurn) : angle;
}
inline Vector3 within_half_turn(const Vector3& angles) {   // @ 0x001C42F8
    return {within_half_turn(angles.x), within_half_turn(angles.y), within_half_turn(angles.z)};
}

}  // namespace msr
