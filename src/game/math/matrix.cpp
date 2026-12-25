#include "game/math/matrix.h"

#include <array>
#include <bit>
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

// Not quite 1 long, and nothing stays nothing. @ 0x001B2798
Vector3 unit(const Vector3& v) {
    const float by = 1.0f / (std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) + 0.0001f);
    return {canonical(v.x * by), canonical(v.y * by), canonical(v.z * by)};
}

Vector3 across(const Vector3& a, const Vector3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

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

Matrix inverse(const Matrix& of) {
    const auto& [r0, r1, r2, r3] = of.rows;
    const float a = r0[0], b = r0[1], c = r0[2], d = r0[3], e = r1[0], f = r1[1], g = r1[2], h = r1[3];
    const float i = r2[0], j = r2[1], k = r2[2], l = r2[3], m = r3[0], n = r3[1], o = r3[2], p = r3[3];
    const float size = a * (f * k * p + g * l * n + h * j * o) + b * (e * l * o + g * i * p + h * k * m) + c * (e * j * p + f * l * m + h * i * n) +
                       d * (e * k * n + f * i * o + g * j * m) - a * (f * l * o + g * j * p + h * k * n) - b * (e * k * p + g * l * m + h * i * o) -
                       c * (e * l * n + f * i * p + h * j * m) - d * (e * j * o + f * k * m + g * i * n);
    if (size == 0.0f) return of;
    const float by = 1.0f / size;
    const float kp = k * p - l * o, jp = j * p - l * n, ip = i * p - l * m, jo = k * n - j * o, io = k * m - i * o, in = j * m - i * n;
    const float gj = g * j - f * k, hi = h * i - e * l, hk = h * k - g * l, fi = f * i - e * j, fl = f * l - h * j, ek = e * k - g * i;
    const float hn = h * n - f * p, gp = g * p - h * o, ep = e * p - h * m, en = e * n - f * m, fo = f * o - g * n, gm = g * m - e * o;
    Matrix out{{{f * kp - g * jp - h * jo, c * jp + d * jo - b * kp, b * gp + c * hn + d * fo, b * hk + c * fl + d * gj},
                {g * ip + h * io - e * kp, a * kp - c * ip - d * io, c * ep + d * gm - a * gp, c * hi + d * ek - a * hk},
                {e * jp - f * ip - h * in, b * ip + d * in - a * jp, d * en - a * hn - b * ep, d * fi - a * fl - b * hi},
                {e * jo - f * io + g * in, b * io - c * in - a * jo, -(c * en) - a * fo - b * gm, -(c * fi) - a * gj - b * ek}}};
    for (auto& row : out.rows)
        for (float& number : row) number = canonical(number * by);
    return out;
}

Vector3 placed(const Matrix& by, const Vector3& v) {
    const auto row = [&](int i) {
        const float* const r = by.rows[i];
        return (v.y * r[1] + v.z * r[2]) + (r[3] + v.x * r[0]);
    };
    const float part = 1.0f / row(3);
    return {canonical(row(0) * part), canonical(row(1) * part), canonical(row(2) * part)};
}

Vector3 turned(const Matrix& by, const Vector3& v) {
    const auto row = [&](int i) { return canonical(v.x * by.rows[i][0] + v.y * by.rows[i][1] + v.z * by.rows[i][2]); };
    return {row(0), row(1), row(2)};
}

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

Matrix turn_about_z(float angle) {
    float sine, cosine;
    sine_and_cosine(angle * 40.743664f, sine, cosine);   // 256 / (2 pi)
    return {{{cosine, -sine, 0, 0}, {sine, cosine, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
}

Matrix turn_by(const Vector3& angles) {
    const auto counts = [](float angle) { return std::bit_cast<int32_t>(std::fabs(angle)) > 0x38D1B717; };   // 0.0001
    if (!counts(angles.x) && !counts(angles.y) && !counts(angles.z)) return scale_matrix(1, 1, 1);
    constexpr float kTurns = 40.743664f;   // 256 / (2 pi)
    float sx, cx, sy, cy, sz, cz;
    sine_and_cosine(angles.x * kTurns, sx, cx);
    sine_and_cosine(angles.y * kTurns, sy, cy);
    sine_and_cosine(angles.z * kTurns, sz, cz);
    const float with_sine = sx * sy, with_cosine = cx * sy;   // turn_matrix multiplies in another order, which rounds otherwise
    return {{{cy * cz, with_sine * cz - cx * sz, with_cosine * cz + sx * sz, 0},
             {cy * sz, with_sine * sz + cx * cz, with_cosine * sz - sx * cz, 0},
             {-sy, sx * cy, cx * cy, 0},
             {0, 0, 0, 1}}};
}

Matrix place_turn_and_scale(const Vector3& place, const Vector3& angles, const Vector3& scale) {
    constexpr float kTurns = 40.743664f;   // 256 / (2 pi)
    return scaled_and_placed(turn_matrix({angles.x * kTurns, angles.y * kTurns, angles.z * kTurns}), place, scale);
}

Matrix look_at(const Vector3& eye, const Vector3& target, const Vector3& up) {
    const Vector3 ahead = unit({target.x - eye.x, target.y - eye.y, target.z - eye.z});
    const Vector3 right = unit(across(ahead, up));
    const Vector3 above = unit(across(right, ahead));
    const Matrix turn{{{right.x, right.y, right.z, 0}, {above.x, above.y, above.z, 0}, {-ahead.x, -ahead.y, -ahead.z, 0}, {0, 0, 0, 1}}};
    return product(turn, {{{1, 0, 0, -eye.x}, {0, 1, 0, -eye.y}, {0, 0, 1, -eye.z}, {0, 0, 0, 1}}});
}

Matrix look_matrix(const Vector3& eye, const Vector3& target, uint32_t look, uint32_t up) {
    Vector3 ahead{target.x - eye.x, target.y - eye.y, target.z - eye.z};
    const float length = std::sqrt(ahead.x * ahead.x + ahead.y * ahead.y + ahead.z * ahead.z);
    if (length < 0.01f) return scale_matrix(1, 1, 1);
    const auto away = [](Vector3& v) { v = {-v.x, -v.y, -v.z}; };
    ahead = {ahead.x / length, ahead.y / length, ahead.z / length};
    Vector3 right = across(ahead, {0, 1, 0}), above = across(right, ahead);
    if (look >= kAxisNegX && look <= kAxisNegZ) {
        look -= 3;
        away(ahead);
        away(right);
    }
    if (up >= kAxisNegX && up <= kAxisNegZ) {
        up -= 3;
        away(above);
        away(right);
    }
    Vector3 x{0, 0, 0}, y = x, z = x;
    if (look == kAxisX) {
        x = ahead;
        y = up == kAxisY ? right : above;
        z = up == kAxisY ? above : right;
        away(z);
    } else if (look == kAxisY) {
        x = up == kAxisX ? above : right;
        y = up == kAxisX ? right : above;
        z = ahead;
        away(z);
    } else if (look == kAxisZ) {
        x = up == kAxisX ? above : right;
        y = ahead;
        z = up == kAxisX ? right : above;
        away(z);
    }
    for (Vector3* const v : {&x, &y, &z}) {
        const float by = 1.0f / (std::sqrt(v->x * v->x + v->y * v->y + v->z * v->z) + 0.0001f);
        *v = {v->x * by, v->y * by, v->z * by};
    }
    return {{{x.x, y.x, z.x, 0}, {x.y, y.y, z.y, 0}, {x.z, y.z, z.z, 0}, {0, 0, 0, 1}}};
}

namespace {

struct Turn {
    float x, y, z, w;
};

// @ 0x005CC9AC
Turn turn_of(const Matrix& m) {
    const auto& [r0, r1, r2, r3] = m.rows;
    const float xx = r0[0], yy = r1[1], zz = r2[2], all = xx + yy + zz;
    if (all > 0.0f) {
        const float by = std::sqrt(all + 1.0f) * 2.0f;
        return {(r2[1] - r1[2]) / by, (r0[2] - r2[0]) / by, (r1[0] - r0[1]) / by, by * 0.25f};
    }
    if (yy < xx && xx > zz) {
        const float by = std::sqrt(xx + 1.0f - yy - zz) * 2.0f;
        return {by * 0.25f, (r0[1] + r1[0]) / by, (r0[2] + r2[0]) / by, (r2[1] - r1[2]) / by};
    }
    if (yy > zz) {
        const float by = std::sqrt(yy + 1.0f - xx - zz) * 2.0f;
        return {(r0[1] + r1[0]) / by, by * 0.25f, (r1[2] + r2[1]) / by, (r0[2] - r2[0]) / by};
    }
    const float by = std::sqrt(zz + 1.0f - xx - yy) * 2.0f;
    return {(r0[2] + r2[0]) / by, (r1[2] + r2[1]) / by, by * 0.25f, (r1[0] - r0[1]) / by};
}

// @ 0x005218E0
Matrix matrix_of(const Turn& t) {
    const auto& [x, y, z, w] = t;
    return {{{1.0f - (y * y + z * z) * 2.0f, (x * y - z * w) * 2.0f, (x * z + y * w) * 2.0f, 0},
             {(x * y + z * w) * 2.0f, 1.0f - (x * x + z * z) * 2.0f, (y * z - x * w) * 2.0f, 0},
             {(x * z - y * w) * 2.0f, (y * z + x * w) * 2.0f, 1.0f - (x * x + y * y) * 2.0f, 0},
             {0, 0, 0, 1}}};
}

}  // namespace

// @ 0x001ECA0C
Vector3 scale_of(const Matrix& m) {
    const auto column = [&](int i) { return std::sqrt(m.rows[0][i] * m.rows[0][i] + m.rows[1][i] * m.rows[1][i] + m.rows[2][i] * m.rows[2][i]); };
    return {column(0), column(1), column(2)};
}

void make_rows_one_long(Matrix& m) {
    for (int row = 0; row < 3; ++row) {
        float(&r)[4] = m.rows[row];
        const float by = canonical(1.0f / std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]));
        for (int i = 0; i < 3; ++i) r[i] = canonical(r[i] * by);
    }
}

Matrix between(const Matrix& a, const Matrix& b, float share) {
    const auto place_of = [](const Matrix& m) { return Vector3{m.rows[0][3], m.rows[1][3], m.rows[2][3]}; };
    const Vector3 place = along(place_of(a), place_of(b), share), scale = along(scale_of(a), scale_of(b), share);
    const Turn from = turn_of(a), to = turn_of(b);
    const float alike = to.x * from.x + to.y * from.y + to.z * from.z + to.w * from.w;
    const float rest = 1.0f - share, toward = crt::lt_or_nan(alike, 0.0f) ? -share : share;
    Turn turn{from.x * rest + to.x * toward, from.y * rest + to.y * toward, from.z * rest + to.z * toward, from.w * rest + to.w * toward};
    if (const float length = std::sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z + turn.w * turn.w); length != 0.0f)
        turn = {turn.x / length, turn.y / length, turn.z / length, turn.w / length};
    return product(product({{{1, 0, 0, place.x}, {0, 1, 0, place.y}, {0, 0, 1, place.z}, {0, 0, 0, 1}}}, matrix_of(turn)), scale_matrix(scale.x, scale.y, scale.z));
}

}  // namespace msr
