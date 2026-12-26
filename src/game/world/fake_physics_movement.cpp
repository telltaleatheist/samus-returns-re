#include "game/world/fake_physics_movement.h"

#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

namespace {

constexpr float kHardly = 0x1.a36e2ep-14f;           // 0.0001

float share() { return canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f); }
Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float length(const Vector3& of) { return canonical(std::sqrt(canonical(canonical(canonical(of.x * of.x) + canonical(of.y * of.y)) + canonical(of.z * of.z)))); }
Vector3 of_length_one(const Vector3& of) { return scaled(of, canonical(1.0f / canonical(length(of) + kHardly))); }

// The way in which it goes on from there, of length 1. @ 0x0038112C
Vector3 thrown_back(const Vector3& way, const Vector3& off) {
    const float into = canonical(canonical(canonical(way.x * off.x) + canonical(way.y * off.y)) + canonical(way.z * off.z));
    return of_length_one(sum(scaled(off, canonical(into * -2.0f)), way));
}

void put(CEntity& entity, const Vector3& to) { entity.place.put_at(to), entity.was_placed = true; }

}  // namespace

constinit CClass CFakePhysicsMovement::s_class = a_class<CFakePhysicsMovement, CMovementComponent>("CFakePhysicsMovement");
void CFakePhysicsMovement::declare(Declare<CFakePhysicsMovement>&) {}

CFakePhysicsMovement::CFakePhysicsMovement() { begin_anew(); }

void CFakePhysicsMovement::begin_anew() {
    constexpr float kHalfTurn = 0x1.91eb86p+1f, kQuarterTurn = 0x1.91eb86p+0f;   // 3.14 and 1.57
    m_gravity = {0, -1500, 0};
    m_time_factor = 1.0f, m_mass = 50.0f;
    m_lies_down = m_lies_x = m_lies_y = m_lies_z = true;
    m_lies = {canonical(share() * kHalfTurn), 0, -kQuarterTurn};
    m_looks_along_way = m_turns_by_speed = false;
    m_turns = {0, 0, 0};
    m_bounces = true;
    m_most_meetings = 5, m_presses = 0.5f, m_lasts = 0;
}

void CFakePhysicsMovement::renew() {
    m_moves = m_falls = true;
    m_waits_for = 0;
    m_speeds_up = {0, -1500, 0};
    m_flies = {0, 0, 0};
    m_fastest = -1.0f;
    m_meetings = 0;
    m_way = m_along_way = m_along_way_turns = {0, 0, 0};
    m_since_begun = 0;
    begin_anew();
}

bool CFakePhysicsMovement::is_at_rest() { return m_moves = false, true; }
void CFakePhysicsMovement::time_is_over() { game_entities().delete_later(*entity); }

bool CFakePhysicsMovement::meets(float delta, Vector3*, Vector3*) {
    const Vector3 from = entity->place.place(), to = sum(from, scaled(m_flies, delta));
    m_way = of_length_one({canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - from.z)});
    const float flat = canonical(std::sqrt(canonical(canonical(m_way.x * m_way.x) + canonical(m_way.z * m_way.z))));
    m_along_way.x = -crt::f32_atan2(-m_way.y, flat);
    m_along_way.y = canonical(-crt::f32_atan2(m_way.z, m_way.x) - 0x1.91eb86p+0f);
    m_along_way = within_half_turn(m_along_way);
    return false;
}

void CFakePhysicsMovement::take_step(float delta) {
    CMovementComponent::take_step(delta);
    delta = canonical(m_time_factor * delta);
    m_since_begun = canonical(m_since_begun + delta);
    if (m_lasts > 0 && m_since_begun > m_lasts) return time_is_over();
    origin_angles = entity->place.angles();
    origin = entity->place.place();
    if (m_waits_for > 0) m_waits_for = canonical(m_waits_for - delta);
    if (!m_moves || m_waits_for > 0) return;

    if (m_falls) m_forces.push_back(scaled(m_gravity, m_mass));
    Vector3 all{0, 0, 0};
    for (const Vector3& each : m_forces) all = sum(all, each);
    m_speeds_up = scaled(all, canonical(1.0f / m_mass));
    m_flies = sum(m_flies, scaled(m_speeds_up, delta));
    if (m_fastest >= 0 && m_fastest < length(m_flies)) m_flies = scaled(of_length_one(m_flies), m_fastest);

    Vector3 at{0, 0, 0}, off{0, 0, 0};
    const bool met = meets(delta, &at, &off);
    if (!met) {
        put(*entity, sum(entity->place.place(), scaled(m_flies, delta)));
    } else {
        if (whole(off.y) > whole(0.8f)) ++m_meetings;
        if (m_meetings > m_most_meetings && is_at_rest()) return;
    }
    m_forces.clear();
    if (met && m_bounces) bounce(delta, at, off);
    turn(delta);
    if (!(delta > 0)) return;
    const float rate = canonical(1.0f / delta);
    const Vector3 now = entity->place.place();
    real_speed = {canonical(canonical(now.x - origin.x) * rate), canonical(canonical(now.y - origin.y) * rate), canonical(canonical(now.z - origin.z) * rate)};
    real_speed_length = length(real_speed);
}

// What throws it back is as strong as what it lost of its speed in this step, but at most 400,000 to 500,000.
void CFakePhysicsMovement::bounce(float delta, const Vector3& at, const Vector3& off) {
    const Vector3 falls = scaled(m_gravity, m_mass), back = thrown_back(m_flies, off);
    const float strong = length(scaled(scaled(scaled(m_flies, -m_presses), m_mass), canonical(1.0f / delta)));
    float most = canonical(400000.0f + canonical(share() * 100000.0f));
    if (strong < most) most = strong;
    put(*entity, sum(at, scaled(off, entity->mC0)));
    m_speeds_up = scaled(sum(falls, scaled(of_length_one(back), most)), canonical(1.0f / m_mass));
    m_flies = scaled(m_speeds_up, delta);
}

void CFakePhysicsMovement::turn(float delta) {
    Vector3 to = entity->place.angles();
    if (m_lies_down && m_meetings > m_most_meetings / 2) {
        entity->mC0 = 4.0f;
        if (m_lies_x) to.x = m_lies.x;
        if (m_lies_y) to.y = m_lies.y;
        if (m_lies_z) to.z = m_lies.z;
    } else if (m_looks_along_way) {
        to = m_along_way = within_half_turn(sum(m_along_way, m_along_way_turns));
    } else {
        to = within_half_turn(sum(to, scaled(m_turns, canonical((m_turns_by_speed ? length(m_flies) : 1.0f) * delta))));
    }
    entity->place.take_angles(to), entity->was_turned = true;
}

}  // namespace msr::game
