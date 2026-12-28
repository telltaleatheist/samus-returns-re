#include "game/behavior/arachnus_behaviors.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/graphics/object_place.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

constinit CClass CArachnusChaseTargetAction::s_class = a_class<CArachnusChaseTargetAction, CChaseTargetAction>("CArachnusChaseTargetAction");
constinit CClass CArachnusBallChaseTargetAction::s_class = a_class<CArachnusBallChaseTargetAction, CChaseTargetAction>("CArachnusBallChaseTargetAction");

// How far that action takes it, the way that it looks.
static Vector3 way_of(CEntity* own, const StringId& name) {
    const CAnimationComponent* const plays = own ? animation_of(*own) : nullptr;
    const Action* const action = plays && !name.empty() ? plays->find_action(StringId("FullBody"), name, false) : nullptr;
    if (!action) return {0, 0, 0};
    const Matrix moved = plays->motion(0, action->seconds, action, false, true, kMotionPlace);
    return turned(turn_by(own->place.angles()), {moved.rows[0][3], moved.rows[1][3], moved.rows[2][3]});
}

void CArachnusChaseTargetAction::declare(Declare<CArachnusChaseTargetAction>& d) { d.field<&CArachnusChaseTargetAction::m_jump>("m_sJumpFront", "jumpfront"); }

void CArachnusChaseTargetAction::begin() {
    CChaseTargetAction::begin();
    m_way = way_of(m_entity, m_jump);
}

BehaviorStatus CArachnusChaseTargetAction::run(float delta) {
    const BehaviorStatus how = CChaseTargetAction::run(delta);
    const auto* const ai = how == BehaviorStatus::kRunning && m_entity ? dynamic_cast<const CArachnusAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    CAnimationComponent* const plays = ai ? animation_of(*m_entity) : nullptr;
    const CEntity* const target = ai ? target_of(*m_entity) : nullptr;
    if (!ai || !ai->own() || !target || !plays || !m_entity->way(Way::kAINavigation)) return how;
    const float here = m_entity->place.place().x, side = m_entity->place.angles().y;
    if (!(m_goal.x < here ? side < 0 : side > 0)) return how;
    const float least = ai->own()->m_least_chase, most = ai->own()->m_most_chase;
    const float wanted = least >= 0 && most >= 0 ? canonical(least + canonical(canonical(most - least) * 0.5f)) : most >= 0 ? canonical(most * 0.5f) : least >= 0 ? least : 0;
    if (wanted <= 0 && !m_jump.empty() && std::fabs(m_way.x) <= std::fabs(canonical(here - target->place.place().x))) plays->play(m_jump);
    return how;
}

void CArachnusBallChaseTargetAction::declare(Declare<CArachnusBallChaseTargetAction>& d) {
    using C = CArachnusBallChaseTargetAction;
    d.field<&C::m_jump_long>("m_sJumpFrontLong", "");
    d.field<&C::m_jump>("m_sJumpFront", "jumpfront");
    d.field<&C::m_jump_short>("m_sJumpFrontShort", "");
}

void CArachnusBallChaseTargetAction::begin() {
    CChaseTargetAction::begin();
    m_way = way_of(m_entity, m_jump);
    m_way_long = way_of(m_entity, m_jump_long);
    m_way_short = way_of(m_entity, m_jump_short);
}

}  // namespace msr::game
