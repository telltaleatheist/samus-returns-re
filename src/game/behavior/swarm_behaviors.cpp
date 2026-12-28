#include "game/behavior/swarm_behaviors.h"

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/declare.h"
#include "game/world/ai_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fleech_swarm.h"
#include "game/world/fx_component.h"
#include "game/world/life_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario.h"

namespace msr::game {

using enum BehaviorStatus;

constinit CClass CIsMarkedToDelete::s_class = a_class<CIsMarkedToDelete, CBaseCondition>("CIsMarkedToDelete");
constinit CClass CIsPlayerInWater::s_class = a_class<CIsPlayerInWater, CBaseCondition>("CIsPlayerInWater");
constinit CClass CIsEntityInFrustum::s_class = a_class<CIsEntityInFrustum, CBaseCondition>("CIsEntityInFrustum");
constinit CClass CParticleEnableEmission::s_class = a_class<CParticleEnableEmission, CBaseAction>("CParticleEnableEmission");
constinit CClass CFleechSwarmDamageAction::s_class = a_class<CFleechSwarmDamageAction, CBaseAction>("CFleechSwarmDamageAction");

namespace {

CFXComponent* effects_of(const CEntity* entity) { return entity ? dynamic_cast<CFXComponent*>(entity->way(Way::kFX)) : nullptr; }

// Null for one that isn't of particles.
HeldEffect* particles_of(const CEntity* entity, const StringId& name) {
    CFXComponent* const effects = effects_of(entity);
    HeldEffect* const its = effects ? effects->effect(name) : nullptr;
    return its && its->m_object.particles() ? its : nullptr;
}

const StringId& swarm() {
    static const StringId kSwarm("swarm");
    return kSwarm;
}

}  // namespace

void CIsEntityInFrustum::declare(Declare<CIsEntityInFrustum>& d) { d.field<&CIsEntityInFrustum::m_target>("m_bTarget", false); }
void CParticleEnableEmission::declare(Declare<CParticleEnableEmission>& d) {
    using C = CParticleEnableEmission;
    d.field<&C::m_name>("m_sFX", "");
    d.field<&C::m_on>("m_bEnable", true);
    d.field<&C::m_then_off>("m_bDisableOnEmpty", true);
    d.field<&C::m_waits>("m_bWaitEmissionStop", true);
}
void CFleechSwarmDamageAction::declare(Declare<CFleechSwarmDamageAction>& d) {
    d.field<&CFleechSwarmDamageAction::m_damage>("m_fDamage", 15.0f);
    d.field<&CFleechSwarmDamageAction::m_every>("m_fDamageEvery", 0.5f);
}

bool CIsMarkedToDelete::holds() const { return m_entity && m_entity->is_going; }   // FIX (A): without an entity the original reads through null

bool CIsPlayerInWater::holds() const { return g_game->m_waters > 0; }

bool CIsEntityInFrustum::holds() const {
    const CEntity* const whose = m_target && m_entity ? target_of(*m_entity) : m_entity;
    return whose && stands_on_screen(*whose);
}

void CParticleEnableEmission::begin() {
    m_effect = m_name.empty() ? nullptr : particles_of(m_entity, m_name);
    if (!m_effect) return;
    if (m_on) m_effect->set_on(true);
    m_effect->m_object.particles()->set_emits(m_on);
    if (!m_on && m_then_off) m_effect->m_object.end_after_last();
}

BehaviorStatus CParticleEnableEmission::run(float) {
    if (!m_effect) return kFailed;
    return !m_on && m_waits && m_effect->m_object.is_alive() ? kRunning : kSuccess;
}

void CFleechSwarmDamageAction::begin() {
    if (HeldEffect* const mist = particles_of(m_entity, swarm())) {   // FIX (A): without it the original reads through null
        mist->m_object.particles()->set_emits(false);
        mist->m_object.end_after_last();
    }
    CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!target) return;
    if (CFleechSwarmEffectsComponent* const leeches = leeches_on(*target)) leeches->begin();
    if (auto* const moves = dynamic_cast<CFleechSwarmMovement*>(m_entity->way(Way::kMovement))) moves->hang_on(*target, nullptr);
}

BehaviorStatus CFleechSwarmDamageAction::run(float) {
    const CFXComponent* const effects = effects_of(m_entity);
    const HeldEffect* const mist = effects ? effects_of(m_entity)->effect(swarm()) : nullptr;
    return mist && !mist->m_object.is_alive() ? kSuccess : kRunning;
}

void CFleechSwarmDamageAction::ends(BehaviorStatus) {
    if (!m_entity) return;                           // FIX (A): the original reads through null
    if (CFXComponent* const effects = effects_of(m_entity)) effects->enable(swarm(), false, false);
    if (CLifeComponent* const life = life_of(*m_entity)) life->die(true, false);
    game_entities().delete_later(*m_entity);
}

}  // namespace msr::game
