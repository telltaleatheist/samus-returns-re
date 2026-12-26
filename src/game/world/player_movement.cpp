#include "game/world/player_movement.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

constinit CClass CPlayerMovement::s_class = an_abstract_class<CPlayerMovement, CCharacterMovement>("CPlayerMovement");

// @ 0x002DD0C8, 0x002DD1D0
void CPlayerMovement::declare(Declare<CPlayerMovement>& d) {
    using C = CPlayerMovement;
    d.read_only<&C::stick_is_forced>("m_bForcedAnalogInput");
    d.field<&C::m_impact_x>("m_fImpactImpulseX", 700.0f);
    d.field<&C::m_impact_y>("m_fImpactImpulseY", 1700.0f);
    d.field<&C::m_impact_air_y>("m_fImpactAirImpulseY", 1200.0f);
    d.field<&C::m_hard_impact_x>("m_fImpactHardImpulseX", 2000.0f);
    d.field<&C::m_hard_impact_y>("m_fImpactHardImpulseY", 3400.0f);
    d.field<&C::m_hard_impact_air_y>("m_fImpactHardAirImpulseY", 2400.0f);
    d.function<&C::set_run_enabled>("SetRunEnabled");
    d.function<&C::force_stick>("StartForcedAnalogInput");
    d.function<&C::free_stick>("StopForcedAnalogInput");
}

// From spikes that stand higher than they do: down, at 0.3 of the speed.
Vector3 CPlayerMovement::impact(const Vector3& angles, const Hit& hit) const {
    static const StringId kTrigger("collidertrigger");
    float x = m_impact_x, up = m_impact_y, air_up = m_impact_air_y;
    const auto halfway = [](float from, float to) { return canonical(from + canonical(canonical(to - from) * 0.5f)); };
    switch (hit.m_strength) {
        case 1: x = halfway(x, m_hard_impact_x), up = halfway(up, m_hard_impact_y), air_up = halfway(air_up, m_hard_impact_air_y); break;
        case 2: x = m_hard_impact_x, up = m_hard_impact_y, air_up = m_hard_impact_air_y; break;
        case 3: x = canonical(m_hard_impact_x * 1.5f), up = canonical(m_hard_impact_y * 1.5f), air_up = canonical(m_hard_impact_air_y * 1.5f); break;
    }
    if ((hit.m_by ? angles.y : entity->place.angles().y) > 0) x = -x;
    float y = in_air ? air_up : up;
    if (hit.m_by && hit.m_kinds & kSpikes && hit.m_by->actor_class && hit.m_by->actor_class->name == kTrigger && hit.m_by->place.place().y > entity->place.place().y) y = canonical(y * -0.3f);
    return {x, y, 0};
}

void CPlayerMovement::start() {
    CCharacterMovement::start();
    stop(true);
}

void CPlayerMovement::step(float delta) {
    CCharacterMovement::step(delta);
    choose_hittable();
}

void CPlayerMovement::choose_hittable() {
    if (!m_hittable) m_hittable = hittable_collider();
}

void CPlayerMovement::take_step(float delta) {
    CCharacterMovement::take_step(delta);
    if (g_level_shapes && m220 > 0) m220 = canonical(m220 - delta), m220 = 0 < m220 ? m220 : 0;
}

void CPlayerMovement::begins_to_play(CEntity* before) {
    renew();
    const auto* const other = before ? dynamic_cast<const CPlayerMovement*>(before->way(Way::kMovement)) : nullptr;
    if (!other) return;
    smart_object = other->smart_object;
    seconds_in_air = other->seconds_in_air;
    seconds_on_ground = other->seconds_on_ground;
}

// Left out: its interpolation part is told (+0x50).
void CPlayerMovement::stop(bool starts_action) {
    CCharacterMovement::stop(starts_action);
    m220 = 0;
    m_stick_x = m_stick_y = 0;
    free_stick();
    if (CAnimationComponent* const its = animation_of(*entity); starts_action && its) its->set_default(StringId("relax"));
}

void CPlayerMovement::player_is_reset(Blackboard&) { stop(true); }

void CPlayerMovement::level_changed() {
    enable(true);
    stop(true);
}

StickNow CPlayerMovement::stick_now() const {
    if (m_stick_is_forced) return {m_stick.x, m_stick.y, canonical(std::sqrt(m_stick.x * m_stick.x + m_stick.y * m_stick.y))};
    const auto* const its = dynamic_cast<const PlayerStick*>(entity->way(Way::kInput));
    return its ? its->stick() : StickNow{};
}

void CPlayerMovement::use_collider(Collider* to) {
    constexpr uint16_t kHers = kCharacterPlayer | kBreakableTileBlocker;
    Collider* const before = collider();
    if (before == to) return;
    if (before) before->set_layers(before->m_layers & ~kHers);
    m_usual = to;
    if (to) to->set_layers(to->m_layers | kHers);            // FIX (A): the original writes through null
}

void CPlayerMovement::ground_changed() {
    CCharacterMovement::ground_changed();
    if (on_ground) landed();
}

bool CPlayerMovement::cannot_steer() const { return m220 > 0 || action_has(*entity, "Ignore Air Movement"); }

bool CPlayerMovement::gives_way(const Touch& touch, Block** which) const {
    const Vector3 &at = touch.m_contact.m_at, from = entity->place.place();
    const Vector3 toward{canonical(at.x - from.x), canonical(at.y - from.y), canonical(at.z - from.z)};
    Block* const block = find_block(touch, &toward);
    if (!block || block->m_kind != BlockKind::kWeight || whole(g_time_speed) < whole(1.0f)) return false;
    if (which) *which = block;
    return std::bit_cast<uint32_t>(touch.m_contact.m_normal.y) <= 0xB4000000 && whole(touch.m_contact.m_toward.y) <= 0x34000000;
}

Collider* CPlayerMovement::hittable_collider() {
    CCollisionComponent* const its = colliders();
    return its ? its->find_marked(kHittablePlayer) : nullptr;
}

}  // namespace msr::game
