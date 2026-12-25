// What test_world_pass.py has beside its glue: ours of the models that the test gives, and what looks into them.
#include <cstring>

#include "../tests/graphics/world_given.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shader_list.h"

using namespace msr;
using namespace msr::game;

void tell(const char* form, int a, int b);   // a note, by the test's glue

namespace msr::game {
bool shows(const ObjectNode& node) { return node.m11 && node.m10; }
void draw_object(Drawer&, const ModelObject& object, const ObjectNode* node) { tell("draw %d %d", int(object.m_triangles), int(node - object.m_nodes.data())); }
}  // namespace msr::game

namespace {
template <class T> struct Made {
    alignas(T) unsigned char room[sizeof(T)]{};
    T& operator*() { return *reinterpret_cast<T*>(room); }
};
}  // namespace

void msr::draw_given(Drawer& drawer, const CameraView& camera, const PassView& view, DrawnItem* const* items, uint32_t count) {
    static Made<Shader> shaders[600];
    static Made<Material> materials[600];
    static Made<ObjectMesh> meshes[600];
    static Made<ModelObject> objects[16];
    std::memset(materials, 0, sizeof materials);
    uint32_t used = 0;
    Made<DrawnModel> holders[16];
    DrawnItem* ones[16];
    for (uint32_t i = 0; i < count; ++i) {
        DrawnModel& holder = *holders[i];
        ones[i] = &holder;
        *ones[i] = *items[i];
        const auto* given = static_cast<const ModelGiven*>(items[i]->m_holder->m_drawn);
        holder.m_holder = reinterpret_cast<ItemHolder*>(&holder), holder.m_drawn = &*objects[i];
        ModelObject& object = *objects[i];
        object.m_nodes.clear();
        if (!given) continue;
        object.m_triangles = given->m_number, object.m40 = given->m_place;
        for (uint32_t n = 0; n < given->m_count; ++n, ++used) {
            const NodeGiven& node = given->m_nodes[n];
            Material& m = *materials[used];
            (*shaders[used]).m_number = node.m_material->m_shader->m_number;
            m.m_shader = &*shaders[used], m.m_state.mAC = node.m_material->m_group, m.m_state.flags = node.m_material->m_flags, m.m_number = node.m_material->m_number;
            (*meshes[used]).m_middle_in_model = node.m_mesh->m_middle;
            object.m_nodes.push_back({&*meshes[used], &m, nullptr, node.m0C, node.m10, node.m11});
        }
    }
    draw_world(drawer, camera, view, List<DrawnLight*>(), ones, count);
}
