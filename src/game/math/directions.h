// Directions, and turns about them.
#pragma once
#include "game/math/matrix.h"
#include "game/math/vector3.h"

namespace msr {

Vector3 one_long(const Vector3& v);                       // @ 0x001B2798, not quite, and nothing stays nothing
Matrix turn_about(const Vector3& axis, float angle);      // @ 0x00190EFC, in radians
Vector3 angles_to(const Vector3& way);                    // @ 0x001EF544, about x and then y

}  // namespace msr
