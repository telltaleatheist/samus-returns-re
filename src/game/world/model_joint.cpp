#include "game/world/model_joint.h"

#include "game/graphics/model_in_pass.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

bool place_of_joint(const CEntity& entity, const StringId& name, Vector3* out) {
    CComponent* const model = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    Matrix joint;
    if (!drawn || !drawn->joint_place(name, joint)) return false;
    *out = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
    return true;
}

}  // namespace msr::game
