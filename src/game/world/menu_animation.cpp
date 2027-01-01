#include "game/world/menu_animation.h"

#include "crt/random.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/actor_actions.h"
#include "game/world/entity.h"

namespace msr::game {

constinit CClass CMenuAnimationChangeComponent::s_class = a_class<CMenuAnimationChangeComponent, CComponent>("CMenuAnimationChangeComponent");

void CMenuAnimationChangeComponent::begin_play() {
    if (CAnimationComponent* const animation = animation_of(*entity)) animation->listen(*this);
}

// After "exit" comes what the file says.
bool CMenuAnimationChangeComponent::action_ended(const Action&) {
    static const StringId kNext[] = {StringId("relax1"), StringId("relax2"), StringId("relax3"), StringId("exit")};
    CAnimationComponent* const animation = animation_of(*entity);
    if (!animation || (animation->m_tree && animation->m_tree->plays("exit", false))) return true;
    animation->play(kNext[crt::random() % 4], -1.0f, kAgain);
    return true;
}

}  // namespace msr::game
