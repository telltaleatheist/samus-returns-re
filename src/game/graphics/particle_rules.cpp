#include "game/graphics/particle_rules.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/graphics/particle_system.h"

namespace msr::game {

using crt::canonical;
using resource::ParticleRule;
using resource::ParticleValue;
using resource::RuleWay;

float random_share() { return float(uint32_t(crt::random()) & 0x7FFF) * std::bit_cast<float>(0x38000100u); }

namespace {

// Where a particle's own numbers of that kind are. They are there: the rule saw to it as the set was made.
float* numbers_of(ParticleSet& set, ParticleValue value, uint32_t particle) {
    switch (value) {
        case ParticleValue::Life: return &set.m_life.m_each[particle];
        case ParticleValue::Place: return &set.m_places.m_each[particle].x;
        case ParticleValue::Axis: return &set.m_axis.m_each[particle].x;
        case ParticleValue::Size: return &set.m_size.m_each[particle].x;
        case ParticleValue::SecondSize: return &set.m_second_size.m_each[particle].x;
        case ParticleValue::Speed: return &set.m_speed.m_each[particle].x;
        case ParticleValue::Color: return &set.m_color.m_each[particle].x;
        case ParticleValue::Alpha: return &set.m_alpha.m_each[particle];
        case ParticleValue::Shift: return &set.m_shift.m_each[particle].x;
        case ParticleValue::Turn: return &set.m_turn.m_each[particle];
        case ParticleValue::Scale: return &set.m_scale.m_each[particle].x;
        case ParticleValue::Start: break;
    }
    return &set.m_moved.m_each[particle].x;
}

// From a to b; b from 1 on, which is asked of the bits. @ 0x005228A8, 0x001B2750, 0x00522904: that one stays at `a` below 0, where no share comes
void put_between(const float* a, const float* b, float share, float* out, uint32_t count) {
    const bool past = std::bit_cast<int32_t>(share) >= 0x3F800000;
    const float rest = 1.0f - share;
    for (uint32_t i = 0; i < count; ++i) out[i] = past ? b[i] : canonical(a[i] * rest + b[i] * share);
}

// @ 0x0057898C, 0x0057878C, 0x00578868
void put_random(const ParticleRule& rule, float* out, uint32_t count) {
    const float* const low = rule.numbers.data();
    const float* const high = low + count;
    if (count > 1 && rule.flag) return put_between(low, high, random_share(), out, count);
    for (uint32_t i = 0; i < count; ++i) out[i] = canonical(low[i] + random_share() * (high[i] - low[i]));
}

// @ 0x006BB620, 0x006BB2B0, 0x006BB464. `past`: how much of its life is over
void put_straight(const ParticleRule& rule, float past, float* out, uint32_t count) {
    const float there = rule.numbers[0], on = rule.numbers[1];
    const float* const first = rule.numbers.data() + 2;
    const float* const second = first + count;
    const float* const third = second + count;
    if (past <= 0.0f)
        std::copy_n(first, count, out);
    else if (past < there)
        put_between(first, second, canonical(past / there), out, count);
    else if (past < on)
        std::copy_n(second, count, out);
    else if (std::bit_cast<int32_t>(past) >= 0x3F800000)
        std::copy_n(third, count, out);
    else
        put_between(third, second, canonical((1.0f - past) / (1.0f - on)), out, count);
}

bool is_ported(const ParticleRule& rule) {
    switch (rule.way) {
        case RuleWay::Constant: case RuleWay::Random: case RuleWay::Straight: case RuleWay::Move: return true;
        case RuleWay::Plus: case RuleWay::Times: return is_ported(*rule.inner);
        default: return false;
    }
}

void apply_to(const ParticleRule& rule, ParticleSet& set, uint32_t particle) {
    const uint32_t count = resource::numbers_of(rule.value);
    float* const own = numbers_of(set, rule.value, particle);
    switch (rule.way) {
        case RuleWay::Constant: std::copy_n(rule.numbers.data(), count, own); break;   // @ 0x006BBBB4, 0x006BB9FC, 0x006BBAC4
        case RuleWay::Random: put_random(rule, own, count); break;
        case RuleWay::Plus:      // @ 0x006BBEE4, 0x006BBC64, 0x006BBD98
        case RuleWay::Times: {   // @ 0x006BC6B8, 0x006BC438, 0x006BC56C
            float before[3];
            std::copy_n(own, count, before);
            apply_to(*rule.inner, set, particle);
            for (uint32_t i = 0; i < count; ++i) own[i] = canonical(rule.way == RuleWay::Plus ? before[i] + own[i] : before[i] * own[i]);
            break;
        }
        case RuleWay::Straight: put_straight(rule, set.past_life(particle), own, count); break;
        case RuleWay::Move: {   // @ 0x00579DF8, 0x00579E70
            const Vector3& speed = set.m_speed.of(particle);
            const float by[3] = {speed.x, speed.y, speed.z};
            float* const moved = &set.m_moved.m_each[particle].x;
            for (int i = 0; i < 3; ++i) {
                const float now = canonical(own[i] + by[i]);
                moved[i] = canonical(now - own[i]);
                own[i] = now;
            }
            break;
        }
        default: break;
    }
}

}  // namespace

void apply(const ParticleRule& rule, ParticleSet& set, std::span<const uint32_t> particles) {
    if (!is_ported(rule)) return;
    for (const uint32_t particle : particles) apply_to(rule, set, particle);
}

}  // namespace msr::game
