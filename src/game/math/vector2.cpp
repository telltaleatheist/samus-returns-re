#include "game/math/vector2.h"

#include <array>
#include <cmath>

#include "crt/arm_float.h"

namespace msr {

using crt::canonical;

namespace {

struct Row {
    float sine, cosine;              // at this step
    float sine_step, cosine_step;    // to the next
};

// The original's rows are at 0x006CA3AC. Ours are worked out by the compiler, from the series of the first eighth of a turn.
constexpr double kStep = 3.14159265358979323846 / 128;

constexpr double series(double x, int first) {   // first: 1 for the sine, 0 for the cosine
    double term = first ? x : 1.0, sum = term;
    for (int n = first + 1; n < 24; n += 2) {
        term *= -x * x / (n * (n + 1));
        sum += term;
    }
    return sum;
}

constexpr double sine_at(int step) {
    step &= 255;
    if (step % 128 == 0) return 0.0;
    if (step > 128) return -sine_at(step - 128);
    if (step > 64) step = 128 - step;
    return step <= 32 ? series(step * kStep, 1) : series((64 - step) * kStep, 0);
}

constexpr std::array<Row, 256> make_rows() {
    std::array<Row, 256> rows{};
    for (int i = 0; i < 256; ++i) {
        const double sine = sine_at(i), cosine = sine_at(i + 64);
        rows[i] = {static_cast<float>(sine), static_cast<float>(cosine), static_cast<float>(sine_at(i + 1) - sine),
                   static_cast<float>(sine_at(i + 65) - cosine)};
    }
    return rows;
}

constexpr std::array<Row, 256> kRows = make_rows();

}  // namespace

void table_sin_cos(float steps, float& sine, float& cosine) {
    float way = std::fabs(steps);
    if (crt::ge_or_nan(way, 65536.0f)) way = canonical(std::fmod(way, 65536.0f));
    const uint32_t whole = crt::to_u32(way) & 0xFFFF;
    const Row& row = kRows[whole & 0xFF];
    const float rest = way - static_cast<float>(whole);
    sine = canonical(row.sine + rest * row.sine_step);
    cosine = canonical(row.cosine + rest * row.cosine_step);
    if (steps < 0.0f) sine = -sine;
}

Vector2 turned(const Vector2& v, float angle) {
    float sine, cosine;
    table_sin_cos(canonical(angle * 0x1.45f306p+5f), sine, cosine);   // 256 / (2 pi)
    return {canonical(v.x * cosine - sine * v.y), canonical(v.x * sine + cosine * v.y)};
}

Vector3 ahead(const Vector3& angles) {
    constexpr float kTurns = 40.743664f;   // 256 / (2 pi)
    if (std::isnan(angles.z)) return {canonical(angles.z), canonical(angles.z), canonical(angles.z)};   // the turn about z does nothing else to it
    float sine_y, cosine_y, sine_x, cosine_x;
    table_sin_cos(angles.y * kTurns, sine_y, cosine_y);
    table_sin_cos(angles.x * kTurns, sine_x, cosine_x);
    return {canonical(sine_y * cosine_x), canonical(0.0f - sine_x), canonical(cosine_y * cosine_x)};
}

// About z, x and y. Without a turn about one of the first two, what it would leave alone isn't touched, which a NaN shows.
Vector3 turned(const Vector3& v, const Vector3& angles) {
    constexpr float kTurns = 40.743664f;   // 256 / (2 pi)
    const auto sum = [](float a, float b, float c, float d) { return canonical(canonical(a * b) + canonical(c * d)); };
    float sine, cosine, across = v.x, up = v.y, deep = v.z;
    if (angles.z != 0) {
        table_sin_cos(canonical(angles.z * kTurns), sine, cosine);
        across = sum(cosine, v.x, -sine, v.y), up = sum(sine, v.x, cosine, v.y);
    }
    if (angles.z != 0 || angles.x != 0) {
        table_sin_cos(canonical(angles.x * kTurns), sine, cosine);
        const float height = up;
        up = sum(cosine, height, -sine, v.z), deep = sum(sine, height, cosine, v.z);
    }
    table_sin_cos(canonical(angles.y * kTurns), sine, cosine);
    return {sum(cosine, across, sine, deep), up, sum(cosine, deep, -sine, across)};
}

}  // namespace msr
