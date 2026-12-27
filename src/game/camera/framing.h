// What several of the camera's controllers count with: how far away it must be for two to fit in the picture, and how it draws near.
#pragma once
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/graphics/screen_point.h"

namespace msr::game::framing {

constexpr float kPi = 0x1.921fb6p+1f, kHalfTurnInverse = 0x1.6c16c2p-8f, kPiInverse = 0x1.45f306p-2f;
constexpr float kWidthByHeight = 1.6666666f;         // @ 0x001B2650

// What the two take up along one axis.
struct Extent {
    float least, most;
    void take(float at) {
        if (crt::ge_or_nan(least, at)) least = at;
        if (crt::le_or_nan(most, at)) most = at;
    }
};

// So far away both fit into what a camera with that field sees. Inline at 0x005A8E90, 0x0041B63C
inline float distance_for(const Extent& across, const Extent& up, float field) {
    using crt::canonical;
    const float half = canonical(canonical(canonical(field * kPi) * kHalfTurnInverse) * 0.5f);
    const float for_width = canonical(canonical(canonical(across.most - across.least) * 0.5f) / crt::f32_tan(half));
    const float down = field_down(canonical(canonical(half * 180.0f) * kPiInverse), kWidthByHeight);
    const float for_height = canonical(canonical(canonical(up.most - up.least) * 0.5f) / crt::f32_tan(canonical(canonical(down * kPi) * kHalfTurnInverse)));
    return crt::le_or_nan(for_width, for_height) ? for_height : for_width;
}

// Nearer by a share that is the greater the farther it is.
inline float nearer(float from, float to, float by) {
    using crt::canonical;
    const float share = canonical(std::fabs(canonical(from - to)) * by);
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return to;
    if (share < 0) return from;
    return canonical(canonical(canonical(1.0f - share) * from) + canonical(to * share));
}

}  // namespace msr::game::framing
