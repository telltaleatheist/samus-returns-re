#include "game/math/matrix.h"

#include <array>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"

namespace msr {

using crt::canonical;

namespace {

// Worked out here, so that every machine gets the same: 256 is once round.
constexpr double sine(int turn) {
    turn &= 255;
    if (turn > 128)
        return -sine(turn - 128);
    const double x = (turn > 64 ? 128 - turn : turn) * (std::numbers::pi / 128);
    double term = x, sum = x;
    for (int n = 2; n < 24; n += 2) {
        term *= -x * x / (n * (n + 1));
        sum += term;
    }
    return sum;
}

// The original has these rows as a table at 0x006CA3AC.
struct SineAndCosine {
    float sine, cosine, to_next_sine, to_next_cosine;
};
constexpr std::array<SineAndCosine, 256> kSines = [] {
    std::array<SineAndCosine, 256> rows{};
    for (int i = 0; i < 256; ++i)
        rows[size_t(i)] = {float(sine(i)), float(sine(i + 64)), float(sine(i + 1) - sine(i)), float(sine(i + 65) - sine(i + 64))};
    return rows;
}();

void sine_and_cosine(float turn, float& sine, float& cosine) {
    // FIX (A): the original takes 65,536 away again and again, and never ends from 2^40 on or for a NaN. Below that this gives the same.
    const float left = std::fmod(std::fabs(turn), 65536.0f);
    const uint32_t whole = crt::to_u32(left);
    const SineAndCosine& row = kSines[whole & 0xFF];
    const float past = left - static_cast<float>(whole);
    sine = row.sine + past * row.to_next_sine;
    cosine = row.cosine + past * row.to_next_cosine;
    if (turn < 0.0f)
        sine = -sine;
}

Matrix scaled_and_placed(Matrix out, const Vector3& place, const Vector3& scale) {
    const float moved[3] = {place.x, place.y, place.z};
    for (int row = 0; row < 3; ++row) {
        out.rows[row][0] = canonical(out.rows[row][0] * scale.x);   // @ 0x001C3394
        out.rows[row][1] = canonical(out.rows[row][1] * scale.y);
        out.rows[row][2] = canonical(out.rows[row][2] * scale.z);
        out.rows[row][3] = canonical(out.rows[row][3] + moved[row]);   // @ 0x001C33C8
    }
    return out;
}

}  // namespace

Matrix product(const Matrix& a, const Matrix& b) {
    Matrix out;
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column) {
            float sum = a.rows[row][0] * b.rows[0][column];
            for (int i = 1; i < 4; ++i)
                sum += a.rows[row][i] * b.rows[i][column];
            out.rows[row][column] = canonical(sum);
        }
    return out;
}

Matrix scale_matrix(float x, float y, float z) { return {{{x, 0, 0, 0}, {0, y, 0, 0}, {0, 0, z, 0}, {0, 0, 0, 1}}}; }

Matrix place_and_scale(const Vector3& place, const Vector3& scale) {
    return scaled_and_placed({{{1, 0, 0, 0}, {0, 1, 0, 0}, {-0.0f, 0, 1, 0}, {0, 0, 0, 1}}}, place, scale);   // no turn
}

Matrix turn_matrix(const Vector3& turns) {
    float sx, cx, sy, cy, sz, cz;
    sine_and_cosine(turns.x, sx, cx);
    sine_and_cosine(turns.y, sy, cy);
    sine_and_cosine(turns.z, sz, cz);
    return {{{cz * cy, sx * cz * sy - cx * sz, sx * sz + cx * cz * sy, 0},
             {sz * cy, cx * cz + sx * sz * sy, cx * sz * sy - sx * cz, 0},
             {-sy, sx * cy, cx * cy, 0},
             {0, 0, 0, 1}}};
}

Matrix place_turn_and_scale(const Vector3& place, const Vector3& angles, const Vector3& scale) {
    constexpr float kTurns = 40.743664f;   // 256 / (2 pi)
    return scaled_and_placed(turn_matrix({angles.x * kTurns, angles.y * kTurns, angles.z * kTurns}), place, scale);
}

}  // namespace msr
