// Three floats: a position, a direction, a scale.
#pragma once
#include <bit>
#include <cstdint>

namespace msr {

struct Vector3 {
    float x;   // +0x00
    float y;   // +0x04
    float z;   // +0x08
};

// @ 0x001B280C
Vector3 scaled(const Vector3& v, float by);

// That share of the way from a to b; b from 1 on, which is asked of the bits: a NaN without a sign is over 1. @ 0x005228A8
inline Vector3 along(const Vector3& a, const Vector3& b, float share) {
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return b;
    const float rest = 1.0f - share;
    return {a.x * rest + b.x * share, a.y * rest + b.y * share, a.z * rest + b.z * share};
}

// Of a line through both, however far it goes on, the place that is nearest. @ 0x00522A50, 0x0053B5E0
Vector3 nearest_on_line(const Vector3& from, const Vector3& to, const Vector3& place);

}  // namespace msr
