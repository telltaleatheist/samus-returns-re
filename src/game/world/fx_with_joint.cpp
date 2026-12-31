#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/world/fx_component.h"

namespace msr::game {

void CFXComponent::show_with_joint(const StringId& name, const StringId& path, const char* joint, const Vector3& at, const Vector3& angles) {
    show_there(name, path, {at, angles, Link::kWithJoint, joint});
}

void CFXComponent::end_and_let_go(const StringId& name) {
    HeldEffect* const its = effect(name);
    if (!its) return;
    let_emit(*its, false);
    its->m_object.end_after_last();
    forget(*its);
    shared_effects().let_fly(its);
}

}  // namespace msr::game
