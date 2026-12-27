#include "game/behavior/gamma_behaviors.h"

#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/gamma_ai.h"

namespace msr::game {

constinit CClass CGammaIsFrozenCondition::s_class = a_class<CGammaIsFrozenCondition, CBaseCondition>("CGammaIsFrozenCondition");
constinit CClass CGammaWantsFleeCondition::s_class = a_class<CGammaWantsFleeCondition, CBaseCondition>("CGammaWantsFleeCondition");
constinit CClass CGammaWantsGotoValveCondition::s_class = a_class<CGammaWantsGotoValveCondition, CBaseCondition>("CGammaWantsGotoValveCondition");
constinit CClass CGenerateNavigablePathAction::s_class = a_class<CGenerateNavigablePathAction, CBaseAction>("CGenerateNavigablePathAction");
constinit CClass CChaseTargetAction::s_class = a_class<CChaseTargetAction, CGotoAction>("CChaseTargetAction");
constinit CClass CGammaChaseTargetAction::s_class = a_class<CGammaChaseTargetAction, CChaseTargetAction>("CGammaChaseTargetAction");
constinit CClass CGammaFleeAction::s_class = a_class<CGammaFleeAction, CBaseAction>("CGammaFleeAction");
constinit CClass CGammaGotoValveAction::s_class = a_class<CGammaGotoValveAction, CBaseAction>("CGammaGotoValveAction");
constinit CClass CGammaWantsUnfrozenAction::s_class = a_class<CGammaWantsUnfrozenAction, CBaseAction>("CGammaWantsUnfrozenAction");

void CGenerateNavigablePathAction::declare(Declare<CGenerateNavigablePathAction>& d) { d.field<&CGenerateNavigablePathAction::m_updates_look>("m_bUpdateViewDirection", true); }

void CChaseTargetAction::declare(Declare<CChaseTargetAction>& d) {
    using C = CChaseTargetAction;
    d.field<&C::m_least>("m_fMinDistance", -1.0f);
    d.field<&C::m_most>("m_fMaxDistance", -1.0f);
    d.field<&C::m_keeps_look>("m_bMaintainViewDirOnReached", false);
    d.field<&C::m_goes_anyway>("m_bIgnoreTargetAccesible", false);
    d.field<&C::m_lets_jump_over>("m_bAllowTargetToJumpOver", true);
    d.field<&C::m_stands_before_end>("m_fMovingToIdleLimitsOffset", 100.0f);
}

static const CGammaAIComponent* gamma_of(const CEntity* entity) { return entity ? dynamic_cast<const CGammaAIComponent*>(entity->way(Way::kAI)) : nullptr; }

bool CGammaIsFrozenCondition::holds() const {
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    return ai && ai->m_is_frozen;
}

bool CGammaWantsFleeCondition::holds() const {
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    return ai && ai->m_wants_to_flee;
}

bool CGammaWantsGotoValveCondition::holds() const {
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    return ai && ai->m_wants_a_valve;
}

BehaviorStatus CGenerateNavigablePathAction::run(float) {
    auto* const ai = m_entity ? dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    if (ai && ai->own()) ai->find_path_along_ground();
    return BehaviorStatus::kSuccess;
}

}  // namespace msr::game
