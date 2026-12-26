#include "game/world/action_asked.h"

#include "game/graphics/animation_nodes.h"
#include "game/world/animation_component.h"

namespace msr::game {

bool start_action(const CEntity& entity, const ActionAsked& asked) {
    CAnimationComponent* const its = animation_of(entity);
    return its && its->play(asked.name, asked.seconds, (asked.only_after ? kOnlyAfter : 0u) | (asked.keeps_seconds ? kKeepsSeconds : 0u), asked.frame);
}

}  // namespace msr::game
