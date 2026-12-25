// The sums on places and directions in the plane that the tests for contact share. For their .cpp files only. docs/collision.md.
#pragma once
#include <bit>
#include <cmath>
#include <cstdint>

#include "crt/arm_float.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::game::plane {

using crt::canonical;

// The original compares some floats as whole numbers: a NaN is then the greatest, and what is below zero less than any above.
inline int32_t whole(float x) { return std::bit_cast<int32_t>(canonical(x)); }
inline int32_t whole_less(float x) { return std::bit_cast<int32_t>(-canonical(x)); }   // of -x
constexpr int32_t kOne = 0x3F800000;

inline Vector2 minus(const Vector2& a, const Vector2& b) { return {canonical(a.x - b.x), canonical(a.y - b.y)}; }
inline Vector2 plus(const Vector2& a, const Vector2& b) { return {canonical(a.x + b.x), canonical(a.y + b.y)}; }
inline Vector2 times(const Vector2& a, float by) { return {canonical(a.x * by), canonical(a.y * by)}; }
inline float dot(const Vector2& a, const Vector2& b) { return a.x * b.x + a.y * b.y; }
inline Vector3 flat(const Vector2& v) { return {v.x, v.y, 0}; }
inline Vector2 xy(const Vector3& v) { return {v.x, v.y}; }

inline Vector2 over_length(const Vector2& v) {
    const float length = std::sqrt(dot(v, v));
    return length == 0.0f ? v : Vector2{canonical(v.x / length), canonical(v.y / length)};
}
inline bool near(float a, float b, float by) { return a - by <= b && a + by >= b; }

// The direction to the left of one, of length 1. Nothing if that one has hardly any length.
inline Vector2 left_of(const Vector2& along) {   // @ 0x0020FBF0
    const float squared = dot(along, along);
    if (whole(squared) <= 0x34000000) return {0, 0};
    const float by = canonical(1.0f / std::sqrt(squared));
    return {-canonical(along.y * by), canonical(along.x * by)};
}

}  // namespace msr::game::plane
