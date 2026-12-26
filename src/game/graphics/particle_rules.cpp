#include "game/graphics/particle_rules.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/graphics/material.h"
#include "game/graphics/particle_system.h"
#include "game/math/directions.h"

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

// The same for one that no rule works on, too.
const Vector3& looked_at(const ParticleSet& set, ParticleValue value, uint32_t particle) {
    switch (value) {
        case ParticleValue::Place: return set.m_places.of(particle);
        case ParticleValue::Axis: return set.m_axis.of(particle);
        case ParticleValue::Size: return set.m_size.of(particle);
        case ParticleValue::SecondSize: return set.m_second_size.of(particle);
        case ParticleValue::Speed: return set.m_speed.of(particle);
        case ParticleValue::Color: return set.m_color.of(particle);
        default: return set.m_moved.of(particle);
    }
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

// From 0 to 1. What the original makes of the set's address there: next_place().
float share_by_clock(const ParticleRule& rule, const ParticleSet& set, uint32_t particle) {
    if (rule.clock == resource::RuleClock::Life) return set.past_life(particle);   // @ 0x00578ACC
    const float noise = float(int32_t(set.m_stands_for)) * std::bit_cast<float>(0x358637BDu), birth = set.m_birth.m_each[particle];
    if (rule.clock == resource::RuleClock::Own) {   // @ 0x0057A4AC
        const float sum = (birth + noise) * std::bit_cast<float>(0x3E64B2EBu) + (float(particle) + noise) * std::bit_cast<float>(0x3F600F90u);
        return canonical(std::fmod(sum, 1.0f));
    }
    const float time = rule.apart ? set.m_clock + noise + float(particle) * std::bit_cast<float>(0x3A83126Fu) + birth : set.m_clock - birth;   // @ 0x005789D0
    return canonical(std::fmod(time, rule.every) / rule.every);
}

// @ 0x00579674, 0x00578C54, 0x005790D4
void put_curve(const ParticleRule& rule, float share, float* out, uint32_t count) {
    const float at = canonical(rule.length * share);
    for (uint32_t i = 0; i < count; ++i) {
        const auto& [without, keys] = rule.curves[i];
        MovingNumber number;
        number.m_count = uint32_t(keys.size());
        number.m_value = without;
        number.m_keys = reinterpret_cast<const uint8_t*>(keys.data());
        out[i] = number.at(at);
    }
}

// Where in the texture the picture is, counted from its middle. At the end of its time it stays as it was. @ 0x0057A25C
void put_picture(const ParticleRule& rule, float share, float* out) {
    const uint32_t count = uint32_t(rule.pictures.size()), which = crt::to_u32(canonical(float(count) * share));
    if (which >= count) return;
    const auto [row, column] = crt::divide(rule.pictures[which], rule.columns);
    out[0] = float(rule.columns - 1) * 0.5f - float(column);
    out[1] = float(rule.rows - 1) * 0.5f - float(row);
}

Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 difference(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }

// The ways that are only for three numbers.
void apply_to(const ParticleRule& rule, ParticleSet& set, uint32_t particle, Vector3& own) {
    Vector3& moved = set.m_moved.m_each[particle];
    const Vector3 before = own;
    switch (rule.way) {
        case RuleWay::Outward: {   // @ 0x0057A010
            Vector3 from = set.m_places.m_each[particle];
            if (rule.flag) from.y = 0;
            if (const ParticleEmitter* const emitter = set.m_emitter.m_each[particle]) from = difference(from, emitter->m_from->place);
            own = sum(own, scaled(one_long(from), rule.numbers[0]));
            break;
        }
        case RuleWay::Turning:   // @ 0x00578B18. The original makes the matrix once, with the rule
            own = turned(turn_about({rule.numbers[0], rule.numbers[1], rule.numbers[2]}, rule.numbers[3]), own);
            moved = difference(own, before);
            break;
        case RuleWay::Facing: {   // @ 0x00579B9C
            const Vector3 angles = angles_to(one_long(looked_at(set, ParticleValue(rule.other), particle)));
            own = {canonical(angles.x + 1.57f), canonical(angles.y + 0.0f), canonical(angles.z + 0.0f)};
            break;
        }
        case RuleWay::Move:   // @ 0x00579DF8
            own = sum(own, set.m_speed.of(particle));
            moved = difference(own, before);
            break;
        case RuleWay::Placed: {   // @ 0x00579944
            own = placed(*set.m_system, own);
            Vector3 &axis = set.m_axis.m_each[particle], &speed = set.m_speed.m_each[particle];
            axis = sum(axis, angles_of(*set.m_system));
            speed = turned(*set.m_system, speed);
            break;
        }
        default: break;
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
        case RuleWay::Curve: put_curve(rule, share_by_clock(rule, set, particle), own, count); break;
        case RuleWay::Pictures: put_picture(rule, share_by_clock(rule, set, particle), own); break;
        case RuleWay::Every: {   // @ 0x006BC2D0, 0x006BC168, 0x006BC000: when it began anew in the last thirtieth of a second
            const float age = canonical(set.m_clock - set.m_birth.m_each[particle]), every = rule.numbers[0];
            if (std::fmod(age, every) < std::fmod(canonical(age - std::bit_cast<float>(0x3D088889u)), every)) apply_to(*rule.inner, set, particle);
            break;
        }
        default: apply_to(rule, set, particle, *reinterpret_cast<Vector3*>(own));
    }
}

}  // namespace

void apply(const ParticleRule& rule, ParticleSet& set, std::span<const uint32_t> particles) {
    for (const uint32_t particle : particles) apply_to(rule, set, particle);
}

}  // namespace msr::game
