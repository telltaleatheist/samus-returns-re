// Two floats: a place on a screen, a size.
#pragma once
#include "game/math/vector3.h"

namespace msr {

struct Vector2 {
    static constexpr unsigned k3dsSize = 8;
    float x;   // +0x00
    float y;   // +0x04
};

// Sine and cosine of an angle in 256ths of a turn, from a table of 256 steps with straight lines between. @ 0x00204A8C
void table_sin_cos(float steps, float& sine, float& cosine);

// Turned by an angle in radians, from the first axis to the second. @ 0x0020153C
Vector2 turned(const Vector2& v, float angle);

// Where a thing with such angles looks: 0, 0, 1 turned by them. Of 0x00247FC8
Vector3 ahead(const Vector3& angles);
inline float looks_to_x(const Vector3& angles) { return ahead(angles).x; }

// Turned by such angles: about z, then x, then y. @ 0x00247FC8
Vector3 turned(const Vector3& v, const Vector3& angles);

}  // namespace msr
