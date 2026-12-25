// What test_world_pass.py has beside its glue: ours of the models that the test gives, and what looks into them.
#include <bit>
#include <cstring>
#include <map>
#include <vector>

#include "../tests/graphics/world_given.h"
#include "game/graphics/billboards.h"
#include "game/graphics/fog.h"
#include "game/graphics/item_pools.h"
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
void draw_billboards(Drawer&, const ObjectNode& node, bool twice) { tell("pictures %d, twice %d", int(node.m_material->m_number), twice); }

void set_fog(bool on) { tell("fog %d", on, 0); }
void set_material(Drawer&, Material& material, bool) { tell("material %d", int(material.m_number), 0); }
namespace {
int number_of(float x) { return std::bit_cast<int>(x); }
}
void draw_mesh(Drawer& drawer, const ObjectMesh& mesh, bool, bool) { tell("mesh %08X at %08X", number_of(mesh.m_middle_in_model.x), number_of(drawer.m_object_place->rows[0][3])); }
void draw_mesh_again(Drawer&, const Matrix& at) { tell("again at %08X, twice", number_of(at.rows[0][3]), 0); }
}  // namespace msr::game

namespace {
template <class T> struct Made {
    alignas(T) unsigned char room[sizeof(T)]{};
    T& operator*() { return *reinterpret_cast<T*>(room); }
};
Made<LargeItemPool> pool;
}  // namespace

LargeItemPool* msr::game::g_large_items = &*pool;

void msr::draw_given(Drawer& drawer, const CameraView& camera, const PassView& view, DrawnItem* const* items, uint32_t count, const SeenGiven* const* seen, uint32_t seen_count) {
    static Made<Shader> shaders[600];
    static Made<Material> materials[600];
    static Made<ObjectMesh> meshes[600];
    static Made<ModelObject> objects[32];
    std::memset(materials, 0, sizeof materials);
    uint32_t used = 0;
    static Made<DrawnModel> holders[32];
    static Made<BillboardItem> pictures[16];
    DrawnItem* ones[16];
    const auto node_of = [&](const NodeGiven& node) {
        Material& m = *materials[used];
        (*shaders[used]).m_number = node.m_material->m_shader->m_number;
        m.m_shader = &*shaders[used], m.m_state.mAC = node.m_material->m_group, m.m_state.flags = node.m_material->m_flags, m.m_number = node.m_material->m_number;
        (*meshes[used]).m_middle_in_model = node.m_mesh->m_middle;
        return ObjectNode{&*meshes[used++], &m, nullptr, node.m0C, node.m10, node.m11};
    };
    const auto make = [&](uint32_t i, const ModelGiven* given) {
        DrawnModel& holder = *holders[i];
        holder.m_holder = reinterpret_cast<ItemHolder*>(&holder), holder.m_drawn = &*objects[i];
        ModelObject& object = *objects[i];
        object.m_nodes.clear();
        if (!given) return;
        object.m_triangles = given->m_number, object.m40 = given->m_place;
        for (uint32_t n = 0; n < given->m_count; ++n) object.m_nodes.push_back(node_of(given->m_nodes[n]));
    };
    for (uint32_t i = 0; i < count; ++i) {
        if (items[i]->m_kind == kBillboardItem) {
            const auto& given = *reinterpret_cast<const PicturesNumbers*>(items[i]->m_holder);
            BillboardItem& ours = *pictures[i];
            ours.m_kind = kBillboardItem, ours.m_part = items[i]->m_part, ours.m_holder = reinterpret_cast<ItemHolder*>(&ours);
            ours.m_node = node_of(given.m_node), ours.m_count = given.m_count, ours.m_twice = given.m_twice != 0;
            ones[i] = &ours;
            continue;
        }
        ones[i] = &*holders[i];
        *ones[i] = *items[i];
        make(i, static_cast<const ModelGiven*>(items[i]->m_holder->m_drawn));
    }
    if (seen) {
        std::map<const OwnerGiven*, uint32_t> owners;
        std::vector<PoolItem> places(seen_count);
        std::vector<PoolItem*> all;
        for (uint32_t i = 0; i < seen_count; ++i) {
            const auto [at, is_new] = owners.emplace(seen[i]->m_owner, uint32_t(16 + owners.size()));
            if (is_new) make(at->second, seen[i]->m_owner->m_drawn);
            places[i].m_owner = &*holders[at->second], places[i].m_place = seen[i]->m_place;
            all.push_back(&places[i]);
        }
        g_large_items->m_seen = all.data(), g_large_items->m_seen_count = seen_count;
        draw_world(drawer, camera, view, List<DrawnLight*>(), ones, count);
        g_large_items->m_seen_count = 0;
        for (uint32_t i = 0; i < seen_count; ++i)
            if (drawer.m_object_place == &places[i].m_place) drawer.m_object_place = &seen[i]->m_place;
        return;
    }
    draw_world(drawer, camera, view, List<DrawnLight*>(), ones, count);
}
