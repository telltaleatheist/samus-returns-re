#include "game/math/quaternion.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"

namespace msr {

namespace {

struct Quaternion {
    float x, y, z, w;
};

// @ 0x00522388
Quaternion of(const Matrix& m) {
    const auto& r = m.rows;
    const float x = r[0][0], y = r[1][1], z = r[2][2];
    int greatest = 0;
    float most = x + y + z;
    if (const float its = x - y - z; its > most) greatest = 1, most = its;
    if (const float its = y - x - z; its > most) greatest = 2, most = its;
    if (const float its = z - x - y; its > most) greatest = 3, most = its;
    const float half = std::sqrt(most + 1.0f) * 0.5f, by = 0.25f / half;
    switch (greatest) {
        case 0: return {(r[1][2] - r[2][1]) * by, (r[2][0] - r[0][2]) * by, (r[0][1] - r[1][0]) * by, half};
        case 1: return {half, (r[0][1] + r[1][0]) * by, (r[2][0] + r[0][2]) * by, (r[1][2] - r[2][1]) * by};
        case 2: return {(r[0][1] + r[1][0]) * by, half, (r[1][2] + r[2][1]) * by, (r[2][0] - r[0][2]) * by};
        default: return {(r[2][0] + r[0][2]) * by, (r[1][2] + r[2][1]) * by, half, (r[0][1] - r[1][0]) * by};
    }
}

// @ 0x00523068
Quaternion one_long(const Quaternion& q) {
    const float length = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (length <= 0) return {0, 0, 0, 1};
    return {q.x / length, q.y / length, q.z / length, q.w / length};
}

// @ 0x0052269C
Quaternion between(const Quaternion& a, Quaternion b, float share) {
    float cosine = (a.x * b.x + a.y * b.y) + (a.z * b.z + a.w * b.w);
    if (cosine < 0) b = {-b.x, -b.y, -b.z, -b.w}, cosine = -cosine;
    const float rest = 1.0f - share;
    const auto mixed = [&](float of_a, float of_b, float by) {
        return one_long({(a.x * of_a + b.x * of_b) / by, (a.y * of_a + b.y * of_b) / by, (a.z * of_a + b.z * of_b) / by, (a.w * of_a + b.w * of_b) / by});
    };
    if (std::bit_cast<int32_t>(crt::canonical(cosine)) > 0x3F7FFF58) return mixed(rest, share, 1);   // 0.99999
    const float angle = crt::f32_acos(cosine);
    return mixed(crt::f32_sin(rest * angle), crt::f32_sin(share * angle), crt::f32_sin(angle));
}

// @ 0x0052253C
Matrix matrix_of(const Quaternion& q) {
    const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z, wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    Matrix m{{{1.0f - (yy + zz) * 2.0f, (xy + wz) * 2.0f, (xz - wy) * 2.0f, 0},
              {(xy - wz) * 2.0f, 1.0f - (xx + zz) * 2.0f, (yz + wx) * 2.0f, 0},
              {(xz + wy) * 2.0f, (yz - wx) * 2.0f, 1.0f - (xx + yy) * 2.0f, 0},
              {0, 0, 0, 1}}};
    for (auto& row : m.rows)
        for (float& x : row) x = crt::canonical(x);
    return m;
}

}  // namespace

Matrix turned_between(const Matrix& a, const Matrix& b, float share) { return matrix_of(between(of(a), of(b), share)); }

}  // namespace msr
