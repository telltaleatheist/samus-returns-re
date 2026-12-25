#include "game/world/action_tags.h"

#include "game/graphics/animation_tree.h"
#include "game/world/animation_component.h"

namespace msr::game {

bool action_has(const CEntity& entity, const char* tag) {
    const CAnimationComponent* const its = animation_of(entity);
    return its && its->m_tree && its->m_tree->tag(StringId(tag));
}

}  // namespace msr::game
