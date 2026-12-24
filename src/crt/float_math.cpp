// The library's own code, in its order of operations: every sum and product below rounds once, as in the original.
// Do not simplify. docs/arm-arithmetic.md, "Sines, angles and powers".
#include "crt/float_math.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

#include "crt/arm_float.h"
#include "crt/float_math_tables.h"

namespace msr::crt {
namespace {

constexpr float kInfinity = std::numeric_limits<float>::infinity();
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();   // 0x7FC00000, what the original's 0 / 0 gives
constexpr uint32_t kSign = 0x80000000, kInfinityBits = 0x7F800000;

uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }
float from_bits(uint32_t b) { return std::bit_cast<float>(b); }
bool negative(float x) { return bits(x) >> 31; }
float magnitude(float x) { return from_bits(bits(x) & ~kSign); }
float with_sign_of(float x, float sign) { return from_bits((bits(x) & ~kSign) | (bits(sign) & kSign)); }

// The bits without the sign, one place up: how the original orders sizes. Above kInfinityTwice are the NaNs.
uint32_t twice(float x) { return bits(x) << 1; }
constexpr uint32_t kInfinityTwice = 0xFF000000;

// To the nearest float with 12 zero bits at the end.
float round_short(float x) { return from_bits((bits(x) + 0x800) & ~0xFFFu); }

// An angle less a whole number of quarter turns. quarters is their number modulo 4, or negative where the angle needs
// none of the arithmetic after it: it is tiny, infinite or a NaN.
struct Reduced {
    float angle;
    int32_t quarters;
};

// 0x001EDA38: from 12867.6 up. It multiplies by the 96 bits of 2/pi that matter for the angle's exponent.
Reduced reduce_large(float x) {
    if (twice(x) >= kInfinityTwice)
        return {x, -1};
    const uint32_t exponent = (twice(x) >> 24) - 120, shift = exponent & 31;
    const uint32_t* words = kTwoOverPi + (exponent >> 5);
    const auto word = [&](int i) { return shift == 0 ? words[i] : words[i] << shift | words[i + 1] >> (32 - shift); };
    const uint64_t digits = kSign | bits(x) << 8;
    const uint64_t high = word(0) * digits, middle = word(1) * digits, low = word(2) * digits;
    const uint64_t tail = (low >> 32) + (middle & 0xFFFFFFFF);
    const uint64_t top = high + (middle >> 32) + (tail >> 32);
    const uint32_t a = static_cast<uint32_t>(top >> 32), b = static_cast<uint32_t>(top), c = static_cast<uint32_t>(tail);

    // The fraction, in three floats, and once more as a short float and the rest.
    const float first = static_cast<float>(static_cast<int32_t>(a << 26 | b >> 19 << 13));
    const float second = static_cast<float>(b << 13) * 0x1p-19f;
    const float third = static_cast<float>(c) * 0x1p-38f;
    const float whole = round_short(first + second + third);
    const float rest = third - (whole - first - second);
    float angle = whole * 0x1.fb5444p-44f;
    angle += rest * 0x1.921fb6p-32f;
    angle += whole * 0x1.92p-32f;
    const uint32_t quarters = (a + 32) >> 6;
    if (negative(x))
        return {-angle, static_cast<int32_t>(0x10000000 - quarters)};
    return {angle, static_cast<int32_t>(quarters)};
}

// The same code at the start of 0x001ED860, 0x001FE540 and 0x001DA0D4.
Reduced reduce(float x) {
    if (twice(x) < 0x7E921FB6)   // within an eighth of a turn
        return {x, twice(x) < 0x73000000 ? -1 : 0};
    if ((bits(x) & ~kSign) >= 0x46490E49)
        return reduce_large(x);
    constexpr float kWhole = 0x1p23f;   // 2^23: adding it rounds to a whole number
    float quarters = x * 0x1.45f306p-1f;
    quarters = negative(x) ? (quarters - kWhole) + kWhole : (quarters + kWhole) - kWhole;
    x -= quarters * 0x1.92p0f;
    x -= quarters * 0x1.fb4p-12f;
    x -= quarters * 0x1.444p-24f;
    x -= quarters * 0x1.68c234p-39f;
    return {x, to_s32(quarters) & 3};
}

float sine_curve(float x) {
    const float square = x * x;
    float p = 0x1.1105b4p-7f - square * 0x1.98da66p-13f;
    p = -0x1.55554p-3f + square * p;
    return x + x * (p * square);
}

float cosine_curve(float x) {
    const float square = x * x;
    float p = 0x1.553f94p-5f + square * -0x1.647572p-10f;
    p = -0x1.ffffbap-2f + square * p;
    return 0x1p0f + square * p;
}

// What sin and tan give where the angle needs no arithmetic.
float same_angle(float x) {
    if (twice(x) == kInfinityTwice)
        return kNan;
    return twice(x) > kInfinityTwice ? canonical(x + x) : x;
}

// The polynomial of asin and acos. The first term is in the caller's.
float arcsine_tail(float square) {
    float p = 0x1.b1158ep-6f + square * 0x1.39fc48p-5f;
    p = 0x1.70ce3cp-5f + square * p;
    p = 0x1.332636p-4f + square * p;
    return 0x1.55555ep-3f + square * p;
}

// The end of atan and atan2: the angle of a tangent of at most 1/2, added to one given in two parts.
float add_arctangent(float tangent, float whole, float rest) {
    const float square = tangent * tangent, cube = tangent * square;
    float p = 0x1.ab711ep-4f + square * -0x1.cb5a5ap-5f;
    p = -0x1.236a1ep-3f + square * p;
    p = 0x1.9990c2p-3f + square * p;
    p = -0x1.55555p-2f + square * p;
    rest += cube * p;
    return rest + tangent + whole;
}

// a * 2^power for a power a single float can't hold.
float scale_twice(float a, int32_t power) {
    const int32_t half = power / 2;
    const float first = from_bits(0x3F800000u + (static_cast<uint32_t>(half) << 23));
    const float second = from_bits(0x3F800000u + (static_cast<uint32_t>(power - half) << 23));
    return second * (first * a);
}

// exp(size) / 2 where exp(size) may be too large: exp of a little more than log 2 less, put right by a factor.
float half_exp(float size) {
    const float e = f32_exp(size - 0x1.62e6p-1f);
    return e + e * 0x1.d0112ep-17f;
}

// The parts log and log10 share. Not for zero, negatives, infinities or NaNs.
struct Parts {
    float mantissa;   // from 15/16 to 15/8
    int32_t exponent;
    uint32_t eighths;   // the table's row: the mantissa is near 1 + eighths / 8
};

Parts take_apart(float x) {
    const int32_t exponent = (static_cast<int32_t>(bits(x) + 0x80000) >> 23) - 127;
    return {from_bits(bits(x) - (static_cast<uint32_t>(exponent) << 23)), exponent, ((bits(x) << 9) + 0x10000000) >> 29};
}

// Where log and log10 answer without arithmetic. A denormal counts as zero in the game's mode, so the original's scaling
// of one never runs.
bool log_special(float x, float& answer) {
    if (bits(x) - 0x00800000 < 0x7F000000)
        return false;
    if (twice(x) > kInfinityTwice)
        answer = canonical(x + x);
    else if (bits(x) == kInfinityBits)
        answer = x;
    else
        answer = x < 0.0f ? kNan : -kInfinity;
    return true;
}

// For pow: whether y is a whole number, and which kind.
enum class Whole { no, odd, even };

Whole whole(uint32_t y) {
    const uint32_t exponent = y << 1 >> 24;
    if (exponent < 127)
        return Whole::no;
    if (exponent >= 151)
        return Whole::even;
    const uint32_t unit = 1u << (150 - exponent);
    if (y & (unit - 1))
        return Whole::no;
    return y & unit ? Whole::odd : Whole::even;
}

// A number in two floats, the first a short one.
struct Pair {
    float high, low;
};

// 16 log2(x). `more` is added to x's exponent.
Pair pow_log(uint32_t x, int32_t more) {
    if (x + 0xC0801000 <= 0x2000) {   // 0x0020BF10: within 2^-11 of 1
        const float t = from_bits(x) - 1.0f;   // exact; the original does it in double
        const float square = t * t;
        const float tail = -(square * (0x1p-1f - t * (0x1.555556p-2f - t * 0x1p-2f)));
        const float high = t * 0x1.716p4f;
        const float low = t * -0x1.7135a8p-9f + tail * 0x1.715476p4f;
        const float sum = round_short(high + low);
        return {sum, (high - sum) + low};
    }
    const uint32_t place = (x + 0x40000) >> 19, row = place & 15;
    const int32_t exponent = static_cast<int32_t>(place << 20 >> 24) - 127;
    const float m = from_bits(x - (static_cast<uint32_t>(exponent) << 23));
    const float c = 1.0f + static_cast<float>(row) * 0x1p-4f;

    // (m - c) / (m + c), in two parts
    const float sum = m + c, short_sum = round_short(sum);
    const float rest_of_sum = (c - short_sum) + m;
    const float inverse = 1.0f / sum;
    float left = m - c;
    const float s = round_short(left * inverse);
    left -= s * short_sum;
    left -= s * rest_of_sum;
    const float s_rest = left * inverse;

    const float s_whole = s + s_rest, square = s_whole * s_whole;
    const float cubic = (0x1.555556p-2f + square * 0x1.99c4fcp-3f) * square;
    float low = s_rest + cubic * s_whole;
    const float half_log = round_short(s + low);
    low = (s - half_log) + low;

    const float product = half_log * 0x1.716p5f;
    float extra = half_log * -0x1.7135a8p-8f;
    extra += low * 0x1.715476p5f;
    const float part = round_short(product + extra);
    const float part_rest = (product - part) + extra;

    const float steps = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(exponent + more) << 4));
    const float log = round_short(part_rest + kPowLogRest[row] + part + kPowLogShort[row] + steps);
    return {log, part_rest - (log - steps - kPowLogShort[row] - part - kPowLogRest[row])};
}

// x^y from the bits of a positive x. A y so large that a product overflows can end in a NaN, as in the original.
float pow_main(uint32_t x, int32_t more, float y, float sign) {
    const Pair log = pow_log(x, more);
    const float y_short = round_short(y), y_rest = y - y_short;
    const float product = log.high * y_short;
    float rest = log.high * y_rest;
    rest += log.low * (y_short + y_rest);
    const float high = round_short(product + rest), low = (product - high) + rest;
    const float all = high + low;

    const int32_t sixteenths = to_s32((all < 0.0f ? -0x1p-1f : 0x1p-1f) + all);
    const int32_t power = sixteenths >> 4;
    const float whole_power = static_cast<float>(power);
    const float t = (high - static_cast<float>(sixteenths)) + low;
    const float e = (0x1.62e43p-5f + t * (0x1.ebff92p-11f + t * 0x1.c6b3f8p-17f)) * t;
    const int row = sixteenths & 15;
    const float mantissa = (kPowExpRest[row] + kPowExp[row] * e) + kPowExpShort[row];

    if (magnitude(whole_power) < 126.0f)
        return canonical(from_bits(to_u32((whole_power + 127.0f) * 0x1p23f)) * (sign * mantissa));
    if (magnitude(whole_power) >= 192.0f)
        return with_sign_of(whole_power >= 0.0f ? kInfinity : 0.0f, sign);
    return canonical(scale_twice(sign * mantissa, to_s32(whole_power)));
}

// 0x0020BD58: x or y is zero, infinite or a NaN.
float pow_special(float x, float y) {
    const uint32_t ix = bits(x), iy = bits(y);
    const auto signaling = [](uint32_t b) { return (b & ~kSign) - 0x7F800001 < 0x3FFFFF; };
    if (signaling(ix) || signaling(iy))
        return canonical(x + y);
    if (bits(x) == 0x3F800000 || twice(y) == 0)
        return 1.0f;
    if (twice(x) > kInfinityTwice || twice(y) > kInfinityTwice)
        return canonical(x + y);
    const bool down = negative(y);
    if (ix == kInfinityBits)
        return down ? 0.0f : kInfinity;
    if (ix == (kInfinityBits | kSign))
        return with_sign_of(down ? 0.0f : kInfinity, whole(iy) == Whole::odd ? -1.0f : 1.0f);
    if (ix == 0)
        return down ? kInfinity : 0.0f;
    if (ix == kSign)
        return with_sign_of(down ? kInfinity : 0.0f, whole(iy) == Whole::odd ? -1.0f : 1.0f);
    if (ix == 0xBF800000)   // -1 to an infinite power
        return 1.0f;
    return (twice(x) >= 0x7F000000) == !down ? kInfinity : 0.0f;
}

}  // namespace

// @ 0x001ED860
float f32_sin(float x) {
    const Reduced r = reduce(x);
    if (r.quarters < 0)
        return same_angle(r.angle);
    const float y = r.quarters & 1 ? cosine_curve(r.angle) : sine_curve(r.angle);
    return r.quarters & 2 ? -y : y;
}

// @ 0x001FE540
float f32_cos(float x) {
    const Reduced r = reduce(x);
    if (r.quarters < 0)
        return twice(r.angle) < kInfinityTwice ? 1.0f : same_angle(r.angle);
    if (r.quarters & 1) {
        const float y = sine_curve(r.angle);
        return r.quarters & 2 ? y : -y;
    }
    const float y = cosine_curve(r.angle);
    return r.quarters & 2 ? -y : y;
}

// @ 0x001DA0D4
float f32_tan(float x) {
    const Reduced r = reduce(x);
    if (r.quarters < 0)
        return same_angle(r.angle);
    const float square = r.angle * r.angle;
    float p = 0x1.0cda18p-9f + square * 0x1.45d376p-7f;
    p = 0x1.9ced14p-6f + square * p;
    p = 0x1.b36b58p-5f + square * p;
    p = 0x1.11426ap-3f + square * p;
    p = 0x1.555452p-2f + square * p;
    const float y = r.angle + r.angle * (p * square);
    return r.quarters & 1 ? canonical(-1.0f / y) : y;
}

// @ 0x001FE194
float f32_asin(float x) {
    if (twice(x) > 0x7F000000)   // past 1
        return twice(x) > kInfinityTwice ? canonical(x + x) : kNan;
    if (twice(x) < 0x72000000)
        return x;
    float whole = 0.0f, rest = 0.0f, square = x * x;
    if (twice(x) > 0x7E000000) {   // past 1/2: from the other end, through the half angle
        square = (1.0f - magnitude(x)) * 0.5f;
        const float root = std::sqrt(square);
        whole = with_sign_of(0x1.92p0f, x);
        rest = with_sign_of(0x1.fb5444p-12f, x);
        x = with_sign_of(root, x) * -2.0f;
    }
    return ((rest + x) + (x * square) * arcsine_tail(square)) + whole;
}

// @ 0x005E8BB4
float f32_acos(float x) {
    if (twice(x) > 0x7F000000)
        return twice(x) > kInfinityTwice ? canonical(x + x) : kNan;
    if (twice(x) < 0x66000000)
        return 0x1.921fb6p0f;
    float whole = 0x1.92p0f, rest = 0x1.fb5444p-12f, square = x * x;
    if (twice(x) > 0x7E000000) {
        square = (1.0f - magnitude(x)) * 0.5f;
        const float root = std::sqrt(square);
        whole = negative(x) ? 0x1.92p1f : 0.0f;
        rest = negative(x) ? 0x1.fb5444p-11f : 0.0f;
        x = with_sign_of(root, x) * -2.0f;
    }
    return ((rest - x) - (x * square) * arcsine_tail(square)) + whole;
}

// @ 0x001D9F64
float f32_atan(float x) {
    if (twice(x) < 0x72000000)
        return x;
    if (twice(x) >= 0x97000000)   // from 2^24
        return twice(x) > kInfinityTwice ? canonical(x + x) : with_sign_of(0x1.921fb6p0f, x);
    float whole = 0.0f, rest = 0.0f;
    if (twice(x) > 0x7F000000) {
        whole = with_sign_of(0x1.92p0f, x);
        rest = with_sign_of(0x1.fb5444p-12f, x);
        x = -1.0f / x;
    }
    if (twice(x) > 0x7E000000) {
        const float half = with_sign_of(0.5f, x);
        whole += with_sign_of(0x1.dacp-2f, x);
        rest += with_sign_of(0x1.9c1586p-16f, x);
        x = (x - half) / (1.0f + x * half);
    }
    return add_arctangent(x, whole, rest);
}

// @ 0x001FE2CC
float f32_atan2(float y, float x) {
    uint32_t iy = bits(y), ix = bits(x);
    const auto ordinary = [](uint32_t b) { return (b << 1) + 0xE8000000 < 0xE5000000; };
    if (!ordinary(iy) || !ordinary(ix)) {
        if (twice(y) > kInfinityTwice || twice(x) > kInfinityTwice)
            return canonical(y + x);
        if ((iy | ix) << 1 == 0) {   // both zero: as if x were infinite
            ix |= kInfinityBits;
            x = from_bits(ix);
        } else if (twice(y) == kInfinityTwice && twice(x) == kInfinityTwice) {   // both infinite: as if both were 1.5
            iy &= ~0x40000000u;
            ix &= ~0x40000000u;
            y = from_bits(iy);
            x = from_bits(ix);
        } else if (twice(y) == kInfinityTwice || twice(x) == 0) {
            iy |= kInfinityBits;
            ix &= kSign;
        } else if (!((iy ^ ix) & 0x40000000)) {   // both very large or both very small
            const float scale = ix & 0x40000000 ? 0x1p-32f : 0x1p32f;
            y *= scale;
            x *= scale;
            iy = bits(y);
            ix = bits(x);
        }
    }
    const int32_t apart = static_cast<int32_t>(iy << 1 >> 24) - static_cast<int32_t>(ix << 1 >> 24);
    const float up = from_bits(iy);
    if (apart > 27)
        return with_sign_of(0x1.921fb6p0f, up);
    if (apart < -26)
        return ix & kSign ? with_sign_of(0x1.921fb6p1f, up) : canonical(y / x);

    float whole = 0.0f, rest = 0.0f, over = y, under = x;
    if (iy << 1 > ix << 1) {
        whole = with_sign_of(0x1.92p0f, up);
        rest = with_sign_of(0x1.fb5444p-12f, up);
        over = x;
        under = -y;
    } else if (ix & kSign) {
        whole = with_sign_of(0x1.92p1f, up);
        rest = with_sign_of(0x1.fb5444p-11f, up);
    }
    if ((bits(under) - bits(over)) << 1 >= 0x01000000)
        return canonical(add_arctangent(over / under, whole, rest));
    const float side = from_bits((bits(over) ^ bits(under)) & kSign);
    const float half = with_sign_of(0.5f, side);
    whole += with_sign_of(0x1.dacp-2f, side);
    rest += with_sign_of(0x1.9c1586p-16f, side);
    return canonical(add_arctangent((over - half * under) / (under + over * half), whole, rest));
}

// @ 0x005E8DD8
float f32_exp(float x) {
    if (twice(x) >= kInfinityTwice)
        return bits(x) == (kInfinityBits | kSign) ? 0.0f : canonical(x + x);
    if (twice(x) < 0x67000000)
        return 1.0f;
    if (twice(x) > 0x85A00000)
        return negative(x) ? 0.0f : kInfinity;
    const int32_t quarters = to_s32(with_sign_of(0.5f, x) + x * 0x1.715476p2f);
    const float steps = static_cast<float>(quarters);
    float t = x - steps * 0x1.62ep-3f;
    t -= steps * 0x1.0bfbe8p-17f;
    float p = 0x1.557624p-3f + t * 0x1.557624p-5f;
    p = 0x1.fffffep-2f + t * p;
    p = 0x1.fffffep-1f + t * p;
    const float e = p * t;
    const int row = quarters & 3;
    const float mantissa = (kExpRest[row] + kExp[row] * e) + kExpShort[row];
    const int32_t power = quarters >> 2;
    if (twice(x) - 0x67000000 <= 0x1E500000)
        return from_bits(to_u32(0x1.fcp29f + static_cast<float>(power) * 0x1p23f)) * mantissa;
    return scale_twice(mantissa, power);
}

// @ 0x0017AE00
float f32_log(float x) {
    float answer;
    if (log_special(x, answer))
        return answer;
    const Parts parts = take_apart(x);
    if (parts.exponent == 0 && parts.eighths == 0) {
        const float t = parts.mantissa - 1.0f;
        float p = -0x1.002214p-2f + t * 0x1.85da42p-3f;
        p = 0x1.555782p-2f + t * p;
        p = -0x1.fffffep-2f + t * p;
        return t + (t * t) * p;
    }
    const float c = 1.0f + static_cast<float>(parts.eighths) * 0.125f, power = static_cast<float>(parts.exponent);
    const float s = (parts.mantissa - c) / (parts.mantissa + c), square = s * s;
    const float tail = (s * square) * (0x1.555554p-1f + square * 0x1.99e2ccp-2f);
    const float high = kLogShort[parts.eighths] + power * 0x1.62ep-1f;
    const float low = kLogRest[parts.eighths] + power * 0x1.0bfbe8p-15f;
    return high + ((low + tail) + s * 2.0f);
}

// @ 0x005E9140
float f32_log10(float x) {
    float answer;
    if (log_special(x, answer))
        return answer;
    const Parts parts = take_apart(x);
    if (parts.exponent == 0 && parts.eighths == 0) {
        const float t = parts.mantissa - 1.0f;
        float p = -0x1.bcf2e4p-4f + t * 0x1.529f24p-4f;
        p = 0x1.287c5ap-3f + t * p;
        p = -0x1.bcb7bp-3f + t * p;
        return ((t * t) * p + t * 0x1.96f62ap-7f) + t * 0x1.bp-2f;
    }
    const float c = 1.0f + static_cast<float>(parts.eighths) * 0.125f, power = static_cast<float>(parts.exponent);
    const float s = (parts.mantissa - c) / (parts.mantissa + c), square = s * s;
    const float tail = (s * square) * (0x1.287a76p-2f + square * 0x1.6405bcp-3f);
    const float high = kLog10Short[parts.eighths] + power * 0x1.344p-2f;
    const float low = kLog10Rest[parts.eighths] + power * 0x1.3509f8p-18f;
    return high + ((low + tail) + s * 0x1.bcb7b2p-1f);
}

// @ 0x0020B850
float f32_pow(float x, float y) {
    uint32_t ix = bits(x);
    uint32_t iy = bits(y);
    const bool plain_x = ix - 0x00800000 < 0x7F000000;
    const uint32_t size = twice(y) + 0x02000000;   // y's size, with the largest ones wrapped to the bottom
    if (size < 0x40000000) {
        if (size >= 0x02000000) {   // tiny: any other tiny number does as well
            if (y == 0.0f) {
                if (twice(x) != 0 && twice(x) < kInfinityTwice)
                    return 1.0f;
            } else {
                iy = (iy & kSign) | 0x1F800000;
                y = from_bits(iy);
            }
        } else if (size >= 0x01000000) {   // infinite or a NaN
            return pow_special(x, y);
        } else {   // huge: half of it does as well
            y = from_bits(iy - 0x00800000);
        }
    }
    if (plain_x)
        return pow_main(ix, 0, y, 1.0f);

    int32_t more = 0;
    if (twice(x) != 0 && twice(x) < 0x01000000) {
        // Meant to scale a denormal up. In the game's mode the product is zero, and pow answers as if x were 2^-154.
        more = -27;
        x *= 0x1p27f;
        ix = bits(x);
        if (!(ix & kSign))
            return pow_main(ix, more, y, 1.0f);
    } else if (ix + kInfinityBits >= 0x7F000000) {
        return pow_special(x, y);
    }
    // A negative x: only for a whole y.
    const Whole kind = whole(iy);
    if (kind == Whole::no)
        return kNan;
    return pow_main(ix & ~kSign, more, y, kind == Whole::odd ? -1.0f : 1.0f);
}

// @ 0x005E9420
float f32_sinh(float x) {
    if (twice(x) >= kInfinityTwice)
        return canonical(x + x);
    if (twice(x) < 0x73000000)
        return x;
    if (twice(x) < 0x7F000000) {
        const float square = x * x;
        const float p = (-0x1.c8d3ep2f + square * -0x1.85cd84p-3f) / (square + -0x1.569f26p5f);
        return x + x * (p * square);
    }
    if (twice(x) > 0x855D589E)
        return with_sign_of(half_exp(magnitude(x)), x);
    const float e = f32_exp(magnitude(x));
    const float y = (e - 1.0f / e) * 0.5f;
    return negative(x) ? -y : y;
}

// @ 0x005E8D28
float f32_cosh(float x) {
    if (twice(x) > kInfinityTwice)
        return canonical(x + x);
    if (twice(x) == kInfinityTwice)
        return kInfinity;
    if (twice(x) > 0x855D589E)
        return half_exp(magnitude(x));
    const float e = f32_exp(magnitude(x));
    return (1.0f / e + e) * 0.5f;
}

// @ 0x005E9574
float f32_tanh(float x) {
    if (twice(x) > kInfinityTwice)
        return canonical(x + x);
    const float size = magnitude(x);
    float y = size;
    if (bits(size) > 0x41102CB3) {
        y = 1.0f;
    } else if (bits(size) > 0x3F0C9F54) {
        y = 1.0f - 2.0f / (f32_exp(size + size) + 1.0f);
    } else if (bits(size) >= 0x39800000) {
        const float square = size * size;
        const float p = ((-0x1.a5c58cp-1f + square * -0x1.f62364p-9f) * square) / (square + 0x1.3c5434p1f);
        y = size + size * p;
    }
    return negative(x) ? -y : y;
}

}  // namespace msr::crt
