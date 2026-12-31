#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/world/fx_component.h"

namespace msr::game {

bool CFXComponent::fire_with_joint(const StringId& path, const char* joint, const Vector3& at, const Vector3& angles) {
    HeldEffect* const its = make(path, false, 0);
    if (!its) return false;
    put(*its, {at, angles, Link::kWithJoint, joint}, "");
    forget(*its);
    shared_effects().let_fly(its);
    return true;
}

}  // namespace msr::game
