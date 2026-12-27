#include "game/behavior/tsumuri_behaviors.h"

#include "game/reflection/declare.h"
#include "game/world/ai_component.h"
#include "game/world/entity.h"
#include "game/world/tsumuri_trail.h"

namespace msr::game {

constinit CClass CSetRotationAction::s_class = a_class<CSetRotationAction, CBaseAction>("CSetRotationAction");
constinit CClass CCanDoAcidDroolCondition::s_class = a_class<CCanDoAcidDroolCondition, CBaseCondition>("CCanDoAcidDroolCondition");
constinit CClass CIsAcidDroolInsidePathCondition::s_class = a_class<CIsAcidDroolInsidePathCondition, CBaseCondition>("CIsAcidDroolInsidePathCondition");

namespace {

const CTsumuriAcidDroolAttack* trail_of(const CEntity& entity) {
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity.way(Way::kAI));
    return ai ? dynamic_cast<const CTsumuriAcidDroolAttack*>(ai->attack_named(String("ACID_DROOL"))) : nullptr;
}

}  // namespace

bool CCanDoAcidDroolCondition::holds() const {
    const CTsumuriAcidDroolAttack* const its = trail_of(*m_entity);
    return its && !its->has_trail() && !its->turns() && its->has_room();
}
bool CIsAcidDroolInsidePathCondition::holds() const {
    const CTsumuriAcidDroolAttack* const its = trail_of(*m_entity);
    return its && its->has_room();
}

void CSetRotationAction::declare(Declare<CSetRotationAction>& d) {
    using C = CSetRotationAction;
    d.field<&C::m_sets_x>("m_bSetX", true);
    d.field<&C::m_sets_y>("m_bSetY", true);
    d.field<&C::m_sets_z>("m_bSetZ", true);
    d.field<&C::m_x>("m_fXValue", 0.0f);
    d.field<&C::m_y>("m_fYValue", 0.0f);
    d.field<&C::m_z>("m_fZValue", 0.0f);
}
void CCanDoAcidDroolCondition::declare(Declare<CCanDoAcidDroolCondition>& d) {
    d.field<&CCanDoAcidDroolCondition::m_value>("m_bValue", false);
    d.field<&CCanDoAcidDroolCondition::m_value_name>("m_sValue", "");
}

BehaviorStatus CSetRotationAction::run(float) {
    Vector3 angles = m_entity->place.angles();
    if (m_sets_x) angles.x = m_x;
    if (m_sets_y) angles.y = m_y;
    if (m_sets_z) angles.z = m_z;
    m_entity->place.take_angles(angles);
    m_entity->was_turned = true;
    return BehaviorStatus::kSuccess;
}

}  // namespace msr::game
