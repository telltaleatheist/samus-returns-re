#include "game/behavior/target_conditions.h"

#include "game/behavior/node_values.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/attack_component.h"
#include "game/world/boss_ai.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"

namespace msr::game {

constinit CClass CDoDamageToTargetRecievedCondition::s_class = a_class<CDoDamageToTargetRecievedCondition, CBaseCondition>("CDoDamageToTargetRecievedCondition");
constinit CClass CIsAttacking::s_class = a_class<CIsAttacking, CBaseCondition>("CIsAttacking");
constinit CClass CIsTargetInsideSpawnPointShapeCondition::s_class = a_class<CIsTargetInsideSpawnPointShapeCondition, CBaseCondition>("CIsTargetInsideSpawnPointShapeCondition");
constinit CClass CIsTargetOnAirCondition::s_class = a_class<CIsTargetOnAirCondition, CBaseCondition>("CIsTargetOnAirCondition");
constinit CClass CTargetDetectedCondition::s_class = a_class<CTargetDetectedCondition, CBaseCondition>("CTargetDetectedCondition");

bool CDoDamageToTargetRecievedCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->m8C0;
}

bool CIsAttacking::holds() const {
    const auto* const attack = m_entity ? dynamic_cast<const CAttackComponent*>(m_entity->way(Way::kAttack)) : nullptr;
    return attack && attack->m_attacks;
}

bool CIsTargetInsideSpawnPointShapeCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    if (const auto* const boss = dynamic_cast<const CBossAIComponent*>(ai)) return boss->m_target_inside;
    const CEntity* const target = ai ? target_of(*m_entity) : nullptr;
    return target && ai->is_inside_spawn_shape(*target, true);
}

bool CIsTargetOnAirCondition::holds() const {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    const auto* const moves = target ? dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement)) : nullptr;
    return moves && moves->in_air;
}

bool CTargetDetectedCondition::holds() const {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!target || !g_level_shapes) return false;    // FIX (A): without a level the original reads through null
    const float side = m_entity->place.angles().y;
    const Vector3 here = shown_place(*m_entity), there = shown_place(*target);
    if (!(side > 0 && there.x > here.x) && !(side < 0 && there.x < here.x)) return false;
    SegmentShape between;
    between.m_from = plane::xy(here), between.m_to = plane::xy(there);
    return !g_level_shapes->m_space.test_shape(m_entity->m38 & 0xFFFF, between, scale_matrix(1, 1, 1), nullptr);
}

}  // namespace msr::game
