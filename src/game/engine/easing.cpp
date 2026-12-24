#include "game/engine/easing.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"

namespace msr::game {

using crt::canonical;

namespace {

int32_t bits(float x) { return std::bit_cast<int32_t>(x); }

// Below a half, by its bits: a negative number is below, a NaN isn't.
bool first_half(float t) { return bits(t) < 0x3F000000; }

float random_fraction() { return static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f; }   // 1/32767, at 0x0013C4E8

}  // namespace

float follow_curve(const float t, const char* letters) {
    const float left = 1.0f - t;
    const float tent = first_half(t) ? t * 2.0f : 2.0f - t * 2.0f;
    float x = t;
    for (; *letters; ++letters) {
        switch (*letters) {
            case '2': x = x * x; break;
            case 'C': x = x * 2.0f * tent - tent; break;
            case 'I': x = left * x; break;
            case 'O': x = tent * x; break;
            case 'P': x = x * 2.0f * left - left; break;
            case 'R': {
                const float r = random_fraction();
                x = -x + r * (x + x);
                break;
            }
            case 'S': x = first_half(x) ? std::sqrt(x * 0.5f) : 1.0f - std::sqrt(0.5f - x * 0.5f); break;
            case 'a': x = x * x * (2.0f - x); break;
            case 'd': x = bits(x) < 0x3DCCCCCD ? 1.0f : x * 0x1.19999ap+0f - 0x1.99999ap-4f; break;   // 1.1 x - 0.1
            case 'i': x = 1.0f - x; break;
            case 'o': x = first_half(x) ? x * 2.0f : 2.0f - x * 2.0f; break;
            case 'q': x = std::sqrt(x); break;
            case 'r': x = random_fraction() * x; break;
            case 's': x = first_half(x) ? x * 2.0f * x : x * 4.0f - x * 2.0f * x - 1.0f; break;
            case 'z': x = x * 2.0f - 1.0f; break;
            default: continue;
        }
        x = canonical(x);
    }
    if (bits(t) == 0x3F800000) {   // at its end a curve that comes out next to 0 or 1 is that
        if ((std::bit_cast<uint32_t>(x) & 0x7FFFFFFF) < 0x3727C5AC)   // 0.00001
            return 0.0f;
        if (std::bit_cast<uint32_t>(x) - 0x3F7FFF59u < 0xFB)
            return 1.0f;
    }
    return x;
}

void Easing::start(float from, float to, float seconds, const StringId& curve) {
    m_from = from;
    m_to = to;
    m_length = seconds;
    m_difference = canonical(to - from);
    m_time = 0.0f;
    if (!(m_curve == curve.c_str()))
        m_curve.set(curve.empty() ? nullptr : curve.c_str());
    m_last = *m_curve.c_str() ? canonical(m_from + follow_curve(1.0f, m_curve.c_str()) * m_difference) : m_to;
}

float Easing::step(float seconds) {
    m_time = canonical(m_time + seconds);
    if (crt::ge_or_nan(m_time, m_length))
        return m_last;
    float t = canonical(m_time / m_length);
    if (*m_curve.c_str())
        t = follow_curve(t, m_curve.c_str());
    return canonical(m_from + t * m_difference);
}

}  // namespace msr::game
