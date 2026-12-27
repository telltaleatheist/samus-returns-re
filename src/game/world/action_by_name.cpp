#include "game/world/action_by_name.h"

#include <algorithm>

#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"

namespace msr::game {

bool action_may_have(const CEntity& entity, const char* name, const char* tag) {
    const CAnimationComponent* const its = animation_of(entity);
    if (!its || !its->m_actions) return false;
    for (const auto* set = its->m_actions->sets.first(); set; set = set->next)
        if (const Action* const action = set->value->find(StringId(name), its->m_place))
            return std::ranges::any_of(action->calls, [wanted = StringId(tag)](const ActionCall& call) { return call.name == wanted; });
    return false;
}

}  // namespace msr::game
