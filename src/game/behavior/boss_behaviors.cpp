#include "game/behavior/boss_behaviors.h"

#include "game/reflection/declare.h"
#include "game/world/alpha_ai.h"
#include "game/world/boss_ai.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"

namespace msr::game {

constinit CClass CIsInsideSpawnPointShapeCondition::s_class = a_class<CIsInsideSpawnPointShapeCondition, CBaseCondition>("CIsInsideSpawnPointShapeCondition");
constinit CClass CIsInCombatCondition::s_class = a_class<CIsInCombatCondition, CBaseCondition>("CIsInCombatCondition");
constinit CClass CIsInGrab::s_class = a_class<CIsInGrab, CBaseCondition>("CIsInGrab");
constinit CClass CIsGrappled::s_class = a_class<CIsGrappled, CBaseCondition>("CIsGrappled");
constinit CClass CFollowIdlePathAction::s_class = a_class<CFollowIdlePathAction, CFollowPathAction>("CFollowIdlePathAction");
constinit CClass CAlphaHasMultiLayerArenaCondition::s_class = a_class<CAlphaHasMultiLayerArenaCondition, CBaseCondition>("CAlphaHasMultiLayerArenaCondition");
constinit CClass CAlphaCheckMultiLayerChangeAction::s_class = a_class<CAlphaCheckMultiLayerChangeAction, CBaseAction>("CAlphaCheckMultiLayerChangeAction");

namespace {
const CAIComponent* ai_of(const CEntity* entity) { return entity ? dynamic_cast<const CAIComponent*>(entity->way(Way::kAI)) : nullptr; }
}  // namespace

bool CIsInsideSpawnPointShapeCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    if (const auto* const boss = dynamic_cast<const CBossAIComponent*>(ai)) return boss->m_is_inside;
    return ai && ai->is_inside_spawn_shape(*m_entity, false);
}

bool CIsInCombatCondition::holds() const {
    const auto* const boss = dynamic_cast<const CBossAIComponent*>(ai_of(m_entity));
    return boss && boss->m_fights;
}

bool CIsGrappled::holds() const {
    const auto* const boss = dynamic_cast<const CBossAIComponent*>(ai_of(m_entity));
    return boss && boss->is_grappled();
}

bool CAlphaHasMultiLayerArenaCondition::holds() const {
    const auto* const alpha = dynamic_cast<const CAlphaAIComponent*>(ai_of(m_entity));
    return alpha && alpha->m_layers.any();
}

void CAlphaCheckMultiLayerChangeAction::begin() {
    if (const auto* const alpha = dynamic_cast<const CAlphaAIComponent*>(ai_of(m_entity)); alpha && alpha->m_layers.any()) m_layer = alpha->m_layers.m_now;
}

BehaviorStatus CAlphaCheckMultiLayerChangeAction::run(float) {
    const auto* const alpha = m_layer != -1 ? dynamic_cast<const CAlphaAIComponent*>(ai_of(m_entity)) : nullptr;
    return alpha && alpha->m_layers.any() && alpha->m_layers.m_now != m_layer ? BehaviorStatus::kFailed : BehaviorStatus::kRunning;
}

bool CIsInGrab::holds() const {
    const CGrabComponent* const its = m_entity ? grab_of(*m_entity) : nullptr;
    return its && its->is_in_grab();
}

const LevelPath* CFollowIdlePathAction::choose_path() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai ? ai->choose_idle_path() : nullptr;
}

}  // namespace msr::game
