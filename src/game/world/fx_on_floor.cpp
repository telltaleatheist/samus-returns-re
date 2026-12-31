#include "game/graphics/shared_effects.h"
#include "game/world/fx_component.h"

namespace msr::game {

void CFXComponent::set_off_on_floor(const StringId& path, const char* joint, const Vector3& at) {
    HeldEffect* const its = make(path, true, 0);
    if (!its) return;
    put_on_floor(*its, {at, {0, 0, 0}, Link::kJoint, joint});
    forget(*its);
    shared_effects().let_fly(its);                   // 0x002673EC
}

}  // namespace msr::game
