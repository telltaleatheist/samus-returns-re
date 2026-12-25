#include "game/graphics/object_mesh.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "crt/arm_float.h"
#include "game/graphics/skeleton.h"
#include "game/graphics/vertex_format.h"
#include "game/resource/model.h"

namespace msr::game {

using crt::canonical;

namespace {

bool is_nothing(float x) {
    constexpr float kNear = 0.001f;   // at 0x006C85A0
    return !(0.0f < x - kNear) && !(x + kNear < 0.0f);
}

float length(const Vector3& v) { return canonical(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z)); }

}  // namespace

ObjectMesh::ObjectMesh() : m_parts(1) {
    static constexpr Matrix kNoTurn{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // at 0x00777C68
    m_parts[0].m_joints.resize(1), m_parts[0].m_rows.resize(1);
    set_joint(0, 0, &kNoTurn);
}

ObjectMesh::ObjectMesh(const resource::Model& model, const resource::ModelMesh& from)
    : m_parts(from.parts.size()), m_shift(from.shift), m_shift_length(length(from.shift)), m_middle{from.place.rows[0][3], from.place.rows[1][3], from.place.rows[2][3]},
      m_size(from.size), m_half_size{canonical(from.size.x * 0.5f), canonical(from.size.y * 0.5f), canonical(from.size.z * 0.5f)}, m_place(from.place),
      m_has_shift(!(is_nothing(from.shift.x) && is_nothing(from.shift.y) && is_nothing(from.shift.z))) {
    if (from.vertices) m_vertices = model.vertices()[size_t(from.vertices - model.file().vertices().data())];
    find_first_use();
    for (size_t i = 0; i < m_parts.size(); ++i) {
        const resource::ModelPart& part = from.parts[i];
        if (part.indices) m_parts[i].m_indices = model.indices()[size_t(part.indices - model.file().indices().data())];
        m_parts[i].m_joints_each = uint8_t(part.joints_each);
        m_parts[i].m_joints.resize(part.joints.size());
        m_parts[i].m_rows.resize(part.joints.size());
    }
}

void ObjectMesh::find_first_use() {
    m_first_use = m_vertices ? m_vertices->m_uses & (0u - m_vertices->m_uses) : 0;
}

// FIX (A): a number past the last joint, or a bending joint that isn't made for it, gives none. The original reads past the joints, or
// through null.
void ObjectMesh::join(const resource::ModelMesh& from, Skeleton& skeleton) {
    for (uint32_t i = 0; i < m_parts.size(); ++i) {
        const uint8_t each = m_parts[i].m_joints_each;
        const auto count = each > 2 ? 0 : each == 0 ? std::min<size_t>(1, from.parts[i].joints.size()) : from.parts[i].joints.size();
        for (uint32_t j = 0; j < count; ++j) {
            const uint32_t number = from.parts[i].joints[j];
            if (number >= skeleton.m_joints.size()) continue;
            const Joint& joint = skeleton.m_joints[number];
            set_joint(i, j, each == 2 ? joint.m_moved.get() : &joint.m_in_model);
        }
    }
    place_box();
}

JointRows ObjectMesh::rows_of(const Matrix& joint) const {
    JointRows out;
    std::memcpy(&out, &joint, sizeof out);
    if (m_has_shift) {
        const Vector3 shift = turned(joint, m_shift);
        out.rows[0][3] = canonical(out.rows[0][3] + shift.x);
        out.rows[1][3] = canonical(out.rows[1][3] + shift.y);
        out.rows[2][3] = canonical(out.rows[2][3] + shift.z);
    }
    return out;
}

void ObjectMesh::set_joint(uint32_t part, uint32_t number, const Matrix* joint) {
    if (part >= m_parts.size() || number >= m_parts[part].m_joints.size() || !joint) return;
    m_parts[part].m_joints[number] = joint;
    m_parts[part].m_rows[number] = rows_of(*joint);
}

void ObjectMesh::take_joints() {
    for (ObjectPart& part : m_parts)
        for (size_t i = 0; i < part.m_joints.size(); ++i)
            if (part.m_joints[i]) part.m_rows[i] = rows_of(*part.m_joints[i]);
}

void ObjectMesh::place_box() {
    const Matrix* const joint = m_parts.empty() || m_parts[0].m_joints.empty() ? nullptr : m_parts[0].m_joints[0];
    m_middle_in_model = joint ? placed(*joint, m_middle) : m_middle;
    m_radius = canonical(length(joint ? turned(*joint, m_size) : m_size) * 0.5f);
    if (!joint) return;
    const auto [x, y, z] = m_half_size;
    const Vector3 corners[8] = {{x, y, z}, {-x, y, z}, {-x, y, -z}, {x, y, -z}, {x, -y, z}, {-x, -y, z}, {-x, -y, -z}, {x, -y, -z}};
    for (int i = 0; i < 8; ++i) m_corners[i] = placed(*joint, placed(m_place, corners[i]));
}

}  // namespace msr::game
