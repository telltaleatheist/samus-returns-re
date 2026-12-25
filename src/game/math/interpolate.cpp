#include "game/math/interpolate.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"

namespace msr {

using crt::canonical;

// @ 0x00522904
float interpolate(float a, float b, float t) {
    if (std::bit_cast<int32_t>(t) >= 0x3F800000)   // t >= 1, by its bits: true for a NaN whose sign is clear
        return b;
    if (t < 0.0f)
        return a;
    return canonical((1.0f - t) * a + b * t);
}

float held_between(float x, float low, float high, uint32_t past_end) {
    if (past_end == 0) return x <= low ? low : x >= high ? high : x;
    if (past_end > 2 || (!(x < low) && crt::le_or_nan(x, high))) return x;
    const float past = x - low, length = high - low;
    float rest = canonical(std::fmod(past, length));
    if (past_end == 1) return canonical(crt::lt_or_nan(rest, 0.0f) ? high + rest : low + rest);
    if (rest < 0.0f) rest = -rest;
    return canonical(crt::to_s32(past / length) & 1 ? high - rest : low + rest);
}

float curved(float past, float length, float a, float slope_a, float slope_b, float b) {
    const float share = past / length, left = share - 1.0f;
    const float turn = (a - b) * (share * 2.0f - 3.0f) * share * share;
    return canonical(turn + past * left * (slope_a * left + share * slope_b) + a);
}

}  // namespace msr
