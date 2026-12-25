// Four rows of four floats. A place is in the last column, as the vertex programs take it.
#pragma once
#include "game/math/vector3.h"

namespace msr {

struct Matrix {
    float rows[4][4];   // +0x00
};

Matrix product(const Matrix& a, const Matrix& b);              // @ 0x001DD414
Matrix scale_matrix(float x, float y, float z);                // @ 0x0016DA54
Matrix place_and_scale(const Vector3& place, const Vector3& scale);   // 0x001E49E4 without a turn

}  // namespace msr
