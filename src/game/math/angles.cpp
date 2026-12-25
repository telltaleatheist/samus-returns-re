#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/math/matrix.h"

namespace msr {

using crt::canonical;

namespace {

// What of a matrix tells its turns, without any scale.
struct Unscaled {
    explicit Unscaled(const Matrix& m)
        : m00(m.rows[0][0]), m10(m.rows[1][0]), m20(m.rows[2][0]), m01(m.rows[0][1]), m21(m.rows[2][1]), m02(m.rows[0][2]), m22(m.rows[2][2]) {
        const Vector3 scale = scale_of(m);
        const auto enough = [](float x) { return std::bit_cast<int32_t>(canonical(x)) > 0x38D1B717; };   // 0.0001
        if (!enough(scale.x) || !enough(scale.y) || !enough(scale.z)) return;
        const float x = canonical(1.0f / scale.x), y = canonical(1.0f / scale.y), z = canonical(1.0f / scale.z);
        m00 = canonical(m00 * x), m10 = canonical(m10 * x), m20 = canonical(m20 * x);
        m01 = canonical(m01 * y), m21 = canonical(m21 * y);
        m02 = canonical(m02 * z), m22 = canonical(m22 * z);
    }
    float m00, m10, m20, m01, m21, m02, m22;
};

}  // namespace

Vector3 angles_of(const Matrix& m) {
    constexpr float kPi = 0x1.921fb6p1f;
    const Unscaled u(m);
    if (u.m20 == -1.0f) return {canonical(crt::f32_atan2(u.m01, u.m02) + kPi), kPi / 2, kPi};
    if (u.m20 == 1.0f) return {canonical(crt::f32_atan2(-u.m01, -u.m02) - kPi), -kPi / 2, kPi};
    const float y = -crt::f32_asin(u.m20), cosine = crt::f32_cos(y);
    return {crt::f32_atan2(canonical(u.m21 / cosine), canonical(u.m22 / cosine)), y, crt::f32_atan2(canonical(u.m10 / cosine), canonical(u.m00 / cosine))};
}

namespace {

// Less whole turns. @ 0x001C42F8
Vector3 within_a_turn(const Vector3& angles) {
    constexpr float kRound = 0x1.921fb6p2f;
    const auto less = [](float angle) {
        angle = canonical(angle - canonical(std::floor(canonical(angle * 0x1.45f306p-3f)) * kRound));
        return std::bit_cast<int32_t>(angle) > 0x40490FDB ? canonical(angle - kRound) : angle;   // more than pi
    };
    return {less(angles.x), less(angles.y), less(angles.z)};
}

bool is_near(float a, float b, float by) { return a - by <= b && a + by >= b; }

}  // namespace

Vector3 angles_of(const Matrix& m, float z_before) {
    constexpr float kPi = 0x1.921fb6p1f;
    const Unscaled u(m);
    Vector3 first, second;
    if (is_near(std::fabs(u.m20), 1.0f, 0x1.ad7f2ap-24f)) {   // 1e-7: it looks straight up or down, and x and z turn it about the same axis
        const bool down = is_near(u.m20, -1.0f, 0x1.ad7f2ap-24f);
        first = down ? Vector3{canonical(crt::f32_atan2(u.m01, u.m02) + z_before), kPi / 2, z_before}
                     : Vector3{canonical(crt::f32_atan2(-u.m01, -u.m02) - z_before), -kPi / 2, z_before};
        second = first;
    } else {
        const float y = -crt::f32_asin(u.m20), other = canonical(kPi - y);
        const auto with = [&u](float y, float cosine) {
            return Vector3{crt::f32_atan2(canonical(u.m21 / cosine), canonical(u.m22 / cosine)), y,
                           crt::f32_atan2(canonical(u.m10 / cosine), canonical(u.m00 / cosine))};
        };
        first = with(y, crt::f32_cos(y));
        second = with(other, crt::f32_cos(other));
    }
    first = within_a_turn(first);
    second = within_a_turn(second);
    const bool first_keeps = is_near(z_before, first.z, 0.001f), second_keeps = is_near(z_before, second.z, 0.001f);
    if (first_keeps != second_keeps) return first_keeps ? first : second;
    const auto all = [](const Vector3& v) { return canonical(std::fabs(v.x) + std::fabs(v.y)) + std::fabs(v.z); };
    return all(first) <= all(second) ? first : second;        // the smaller turns
}

}  // namespace msr
