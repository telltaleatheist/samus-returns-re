#include "game/world/player_movement.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/reflection/declare.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;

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

Collider* CPlayerMovement::hittable_collider() {
    CCollisionComponent* const its = colliders();
    return its ? its->find_marked(kHittablePlayer) : nullptr;
}

}  // namespace msr::game
