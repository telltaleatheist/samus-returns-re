#include "game/world/model_joint.h"

#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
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

const StringId* second_joint(const CEntity& entity) {
    CComponent* const part = entity.way(Way::kModelUpdater);
    const DrawnModel* const drawn = part ? part->drawn_model() : nullptr;
    if (!drawn || !drawn->model() || drawn->model()->m_skeleton->m_joints.size() < 2) return nullptr;
    return &drawn->model()->m_skeleton->m_joints[1].m_name;
}

}  // namespace msr::game
