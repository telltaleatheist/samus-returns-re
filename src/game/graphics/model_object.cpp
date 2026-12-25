#include "game/graphics/model_object.h"

#include <algorithm>
#include <bit>

#include "game/engine/game_clock.h"
#include "game/graphics/vertex_format.h"
#include "game/resource/model.h"

namespace msr::game {

void LoadedObject::set_resource(resource::Resource* resource) {
    m_resource = resource;
    if (!resource) return;
    m_graphics = dynamic_cast<resource::GraphicsResource*>(resource);
    fill();
}

ObjectMeshId* ModelObject::find_id(uint32_t name) {
    for (size_t i = m_ids.size(); i-- > 0;)
        if (m_ids[i].m_name.hash() == name) return &m_ids[i];
    return nullptr;
}

void ModelObject::settle() {
    if (!m_skeleton || m_skeleton->m_settled) return;
    for (Joint& joint : m_skeleton->m_joints) joint.settle();
    m_skeleton->m_settled = true;
    for (ObjectMesh& mesh : m_meshes) mesh.take_joints();
}

void ModelObject::step(float seconds) {
    settle();
    if (std::bit_cast<int32_t>(seconds) <= std::bit_cast<int32_t>(0.001f) || m_moved_in == g_step_count) return;
    m_moved_in = g_step_count;
    for (const auto& animation : m_material_animations)
        if (animation) animation->step(seconds);
}

int32_t ModelObject::find_material(const StringId& name) const {
    for (size_t i = m_materials.size(); i-- > 0;)
        if (name_hash(m_materials[i].m_from->name) == name.hash()) return int32_t(i);
    return -1;
}

// A fourth color is the next material's first, as in the original. FIX (A): nothing past the last, where the original writes behind the object, or
// for a material that a model given later doesn't have.
void ModelObject::set_mix_color(uint32_t material, uint32_t which, const float (&color)[4]) {
    const uint64_t place = uint64_t(material) * 3 + which;
    if (material >= m_materials.size() || place >= kMovedMaterials * 3) return;
    float(&kept)[4] = m_mix[place / 3][place % 3];
    std::copy_n(color, 4, kept);
    if (which >= 3) return;
    Material& of = m_materials[material];
    if (of.m_mix[which] != of.m_from->colors.mix[which]) return;
    of.m_mix[which] = kept;
    of.take_mix_color(which);
}

// FIX (A): a resource that isn't a loaded model gives nothing; a material's animation without a material, or a node without its mesh or
// material, is passed over. The original reads through null, or before or past the materials and meshes.
void ModelObject::fill() {
    if (!m_graphics || !m_graphics->model()) return;
    const resource::Model& model = *m_graphics->model();
    const resource::ModelFile& file = model.file();
    m_skeleton = std::make_unique<Skeleton>(model);
    m_meshes.reserve(file.meshes().size());
    for (const resource::ModelMesh& from : file.meshes()) {
        ObjectMesh& mesh = m_meshes.emplace_back(model, from);
        for (const ObjectPart& part : mesh.m_parts) {
            const uint32_t triangles = part.m_indices ? part.m_indices->m_held / 3 : 0;
            m_triangles += triangles;
            if (part.m_joints_each == 2) m_bent_triangles += triangles;
        }
        mesh.join(from, *m_skeleton);
    }
    m_materials.reserve(file.materials().size());
    for (const resource::ModelMaterial& from : file.materials()) m_materials.emplace_back(model, from);
    for (const resource::ModelMaterialAnimation& from : file.material_animations())
        m_material_animations.push_back(from.material ? start_animation(from, m_materials[size_t(from.material - file.materials().data())]) : nullptr);
    m_ids.reserve(file.mesh_ids().size());
    for (const resource::ModelMeshId& from : file.mesh_ids()) m_ids.push_back({StringId(from.name), uint8_t(from.shown) != 0});
    m_nodes.resize(file.nodes().size());
    for (size_t i = 0; i < m_nodes.size(); ++i) {
        const resource::ModelNode& from = file.nodes()[i];
        if (!from.mesh || !from.material) continue;
        m_nodes[i] = {&m_meshes[size_t(from.mesh - file.meshes().data())], &m_materials[size_t(from.material - file.materials().data())],
                      from.id ? find_id(name_hash(from.id->name)) : nullptr, from.m10, uint8_t(from.m0C)};
    }
    for (const Material& material : m_materials) m_flags |= material.m_state.flags;
}

}  // namespace msr::game
