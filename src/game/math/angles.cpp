#include <bit>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/math/matrix.h"

namespace msr {

using crt::canonical;

Vector3 angles_of(const Matrix& m) {
    constexpr float kPi = 0x1.921fb6p1f;
    const Vector3 scale = scale_of(m);
    float m00 = m.rows[0][0], m10 = m.rows[1][0], m20 = m.rows[2][0], m01 = m.rows[0][1], m21 = m.rows[2][1], m02 = m.rows[0][2], m22 = m.rows[2][2];
    const auto enough = [](float x) { return std::bit_cast<int32_t>(canonical(x)) > 0x38D1B717; };   // 0.0001
    if (enough(scale.x) && enough(scale.y) && enough(scale.z)) {
        const float x = canonical(1.0f / scale.x), y = canonical(1.0f / scale.y), z = canonical(1.0f / scale.z);
        m00 = canonical(m00 * x), m10 = canonical(m10 * x), m20 = canonical(m20 * x);
        m01 = canonical(m01 * y), m21 = canonical(m21 * y);
        m02 = canonical(m02 * z), m22 = canonical(m22 * z);
    }
    if (m20 == -1.0f) return {canonical(crt::f32_atan2(m01, m02) + kPi), kPi / 2, kPi};
    if (m20 == 1.0f) return {canonical(crt::f32_atan2(-m01, -m02) - kPi), -kPi / 2, kPi};
    const float y = -crt::f32_asin(m20), cosine = crt::f32_cos(y);
    return {crt::f32_atan2(canonical(m21 / cosine), canonical(m22 / cosine)), y, crt::f32_atan2(canonical(m10 / cosine), canonical(m00 / cosine))};
}

}  // namespace msr
