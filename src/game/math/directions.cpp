#include "game/math/directions.h"

#include <cmath>

#include "crt/float_math.h"

namespace msr {

Vector3 one_long(const Vector3& v) { return scaled(v, 1.0f / (std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) + 0.0001f)); }

Matrix turn_about(const Vector3& axis, float angle) {
    const auto [x, y, z] = one_long(axis);
    const float cosine = crt::f32_cos(angle), sine = crt::f32_sin(angle), rest = 1.0f - cosine;
    return {{{cosine + rest * (x * x), x * y * rest - z * sine, x * z * rest + y * sine, 0},
             {y * x * rest + z * sine, cosine + rest * (y * y), y * z * rest - x * sine, 0},
             {z * x * rest - y * sine, z * y * rest + x * sine, cosine + rest * (z * z), 0},
             {0, 0, 0, 1}}};
}

Vector3 angles_to(const Vector3& way) {
    return {crt::f32_atan2(-way.y, std::sqrt(way.x * way.x + way.z * way.z)), crt::f32_atan2(way.x, way.z), 0.0f};
}

}  // namespace msr
