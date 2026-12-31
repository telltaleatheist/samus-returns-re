// A file of its own, as many tests put their own functions in place of action_tags.cpp.
#include <algorithm>

#include "game/graphics/animation_tree.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"

namespace msr::game {

bool action_is_not_over(const CEntity& entity, const StringId& name) {
    const CAnimationComponent* const its = animation_of(entity);
    return its && its->m_tree && std::ranges::any_of(its->m_tree->m_animated, [&name](const CAnimatedNode* node) {
        const CAnimatedNode::Playing& playing = node->m_playing;
        if (!node->m_runs || !playing.m28 || !(playing.m28->name == name)) return false;
        return playing.m28->m04 == Action::kRepeats || playing.m28->seconds != playing.m10;
    });
}

}  // namespace msr::game
