#include "game/world/homing_movement.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/collision_component.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"

namespace msr::game {

using crt::canonical;

constinit CClass CHomingMovement::s_class = a_class<CHomingMovement, CProjectileMovement>("CHomingMovement");
constinit CClass CEnergyWaveMovement::s_class = a_class<CEnergyWaveMovement, CHomingMovement>("CEnergyWaveMovement");

Vector3 CHomingMovement::target_place() const {
    const CEntity* const its = m_target.get();
    if (!its) return {0, 0, 0};                      // FIX (A): the original reads through null
    if (m_joint.empty()) return its->place.place();
    Vector3 at{0, 0, 0};
    place_of_joint(*its, m_joint, &at);
    return at;
}

void CHomingMovement::remember_place(float delta) {
    CProjectileMovement::remember_place(delta);
    if (!m_target.get()) return;
    const Vector3 there = target_place();
    way = {canonical(canonical(there.x + m_beside.x) - origin.x), canonical(canonical(there.y + m_beside.y) - origin.y), canonical(canonical(there.z + m_beside.z) - origin.z)};
    m_away = canonical(std::sqrt(canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z))));
    if (m_away != 0) way = {canonical(way.x / m_away), canonical(way.y / m_away), canonical(way.z / m_away)};
}

void CHomingMovement::go_on(float delta, Vector3& to) {
    fly_with(how_much);
    CProjectileMovement::go_on(delta, to);
}

bool CHomingMovement::is_over(float delta) {
    if (CProjectileMovement::is_over(delta)) return true;
    const CEntity* const its = m_target.get();
    const CLifeComponent* const life = its ? life_of(*its) : nullptr;
    if (!life || life->is_dead()) return true;
    auto* const colliders = static_cast<CCollisionComponent*>(its->way(Way::kCollision));
    return !colliders || !colliders->enabled() || !colliders->find_marked(m_layers);
}

void CEnergyWaveMovement::start() {
    CHomingMovement::start();
    m_follows_shooter = false;
}

void CEnergyWaveMovement::remember_place(float delta) {
    CHomingMovement::remember_place(delta);
    if (!(m_away > 0)) return;
    float share = canonical(canonical(m_away - m_slowest_at) / m_fastest_from);
    if (share <= 0) share = 0;
    else if (share >= 1) share = 1;
    const float wants = canonical(m_slowest + canonical(share * canonical(m_fastest - m_slowest)));
    how_much = canonical(how_much + canonical(canonical(canonical(wants - how_much) * delta) * 5.0f));
}

HitResult CEnergyWaveMovement::strike(CEntity& whom) {
    CLifeComponent* const life = life_of(whom);
    if (!life) return HitResult::kNothing;
    Hit hit = m_hit;
    const HitResult result = life->hit(hit);
    const Vector3 angles = angles_to(hit.m_contact.m_toward);
    if (result == HitResult::kHurt) show_hit(hit.m_contact.m_at, angles, {1, 1, 1}, StringId());
    else did_no_harm(hit.m_contact.m_at, angles);
    return result;
}

bool CEnergyWaveMovement::hit_entity(const Touch& touch, CEntity& whom) {
    if (m_target.get() != &whom) return false;
    m_hit.m_edge = ShapeListener::kNoEdge;
    m_hit.m_contact = {touch.m_contact.m_at, way, {0, 0, 0}, 0, Contact::kAt | Contact::kToward};
    m_hit.m_touched = touch.m_collider.get();
    strike(whom);
    return true;
}

}  // namespace msr::game
