#include "game/graphics/skeleton.h"

#include "game/resource/model.h"

namespace msr::game {

void Joint::settle() {
    if (!m_place || m_stays) return;
    m_in_model = m_parent ? product(m_parent->m_in_model, *m_place) : *m_place;
    if (!m_moved) return;
    if (!m_back) m_back = std::make_unique<Matrix>(inverse(m_in_model));
    *m_moved = product(m_in_model, *m_back);
}

// A parent counts only when it comes before its child, as in all but one of the game's files.
// FIX (A): a joint without a place stays unsettled, where the original reads from address 0x24.
Skeleton::Skeleton(const resource::Model& model) : m_joints(model.file().joints().size()) {
    const auto& transforms = model.file().transforms();
    for (size_t i = 0; i < m_joints.size(); ++i) {
        const resource::ModelJoint& from = model.file().joints()[i];
        Joint& joint = m_joints[i];
        joint.m_name = StringId(from.name);
        if (from.transform) joint.m_at_rest = joint.m_place = &model.transforms()[size_t(from.transform - transforms.data())];
        if (from.m0C) joint.m_moved = std::make_unique<Matrix>(scale_matrix(1, 1, 1));
        if (*from.parent)
            if (Joint* const parent = find(name_hash(from.parent)); parent && parent < &joint) {
                joint.m_parent = parent;
                parent->m_children.push_back(&joint);
            }
    }
    for (Joint& joint : m_joints) joint.settle();
    m_settled = true;
}

Joint* Skeleton::find(uint32_t name) {
    for (Joint& joint : m_joints)
        if (joint.m_name.hash() == name) return &joint;
    return nullptr;
}

}  // namespace msr::game
