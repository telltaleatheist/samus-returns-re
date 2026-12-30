// A model for a test without a file: it is all joints, which are where the test says.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/math/matrix.h"
#include "game/world/model_component.h"

struct MadeUpJoints {                                // it stays to the test's end
    explicit MadeUpJoints(const std::vector<std::string>& joints) : m_bones(static_cast<msr::game::Skeleton*>(::operator new(sizeof(msr::game::Skeleton)))) {   // it can only be made of a model's file
        std::construct_at(&m_bones->m_joints, joints.size());
        m_bones->m_settled = true;
        for (size_t i = 0; i < joints.size(); ++i) m_bones->m_joints[i].m_name = msr::StringId(joints[i].c_str());
        m_looks.m_skeleton.reset(m_bones);
        m_held.m_object.m_item->m_drawn = &m_looks;
        m_part.m_held = &m_held;
    }
    // `next` gives twelve numbers for each, row by row.
    template <typename Next>
    void place(const Next& next) {
        for (auto& each : m_bones->m_joints) {
            msr::Matrix joint = msr::scale_matrix(1, 1, 1);
            for (int row = 0; row < 3; ++row)
                for (float& its : joint.rows[row]) its = next();
            each.m_in_model = joint;
        }
    }

    msr::game::Skeleton* m_bones;
    msr::game::ModelObject m_looks;
    msr::game::HeldModel m_held;
    msr::game::CModelUpdaterComponent m_part;
};
