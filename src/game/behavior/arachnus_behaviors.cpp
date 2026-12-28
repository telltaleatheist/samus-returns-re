#include "game/behavior/arachnus_behaviors.h"

#include "game/graphics/object_place.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"

namespace msr::game {

constinit CClass CArachnusBallChaseTargetAction::s_class = a_class<CArachnusBallChaseTargetAction, CChaseTargetAction>("CArachnusBallChaseTargetAction");

void CArachnusBallChaseTargetAction::declare(Declare<CArachnusBallChaseTargetAction>& d) {
    using C = CArachnusBallChaseTargetAction;
    d.field<&C::m_jump_long>("m_sJumpFrontLong", "");
    d.field<&C::m_jump>("m_sJumpFront", "jumpfront");
    d.field<&C::m_jump_short>("m_sJumpFrontShort", "");
}

void CArachnusBallChaseTargetAction::begin() {
    CChaseTargetAction::begin();
    const CAnimationComponent* const plays = m_entity ? animation_of(*m_entity) : nullptr;
    const auto way_of = [&](const StringId& name) -> Vector3 {
        const Action* const action = plays && !name.empty() ? plays->find_action(StringId("FullBody"), name, false) : nullptr;
        if (!action) return {0, 0, 0};
        const Matrix moved = plays->motion(0, action->seconds, action, false, true, kMotionPlace);
        return turned(turn_by(m_entity->place.angles()), {moved.rows[0][3], moved.rows[1][3], moved.rows[2][3]});
    };
    m_way = way_of(m_jump);
    m_way_long = way_of(m_jump_long);
    m_way_short = way_of(m_jump_short);
}

}  // namespace msr::game
