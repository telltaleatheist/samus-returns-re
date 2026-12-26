// What test_mesh_drawing.py has beside its glue: ours of what the test gives, and what takes a material.
#include <cstring>
#include <deque>
#include <map>
#include <new>

#include "../tests/graphics/mesh_given.h"
#include "../tests/graphics/pictures_given.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/model_cover.h"
#include "game/graphics/model_object.h"
#include "game/graphics/pixel_settings.h"
#include "game/graphics/program_choice.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/texture_units.h"

using namespace msr;
using namespace msr::game;

void tell(const char* form, int a, int b, int c);   // a note, by the test's glue
static bool (*is_there)();

namespace msr::game {
Shader* ShaderList::find(const StringId&) const { return nullptr; }
std::unique_ptr<TextureStates> keep_textures() { tell("keep_textures", 0, 0, 0); return std::make_unique<TextureStates>(); }
void use_kept_textures(const TextureStates&) { tell("use_textures", 0, 0, 0); }
void drop_kept_textures() {}
std::unique_ptr<DrawState> keep_state() { tell("keep_state", 0, 0, 0); return std::make_unique<DrawState>(); }
void use_kept_state(const DrawState&) { tell("use_state", 0, 0, 0); }
ModelObject* ModelCover::begin(uint32_t index) {
    tell("begin %d", int(index), 0, 0);
    return is_there() ? m_covered[index].m_model : nullptr;
}
void ModelCover::end(uint32_t index) { tell("end %d", int(index), 0, 0); }
void set_texture_places(Drawer&, const Material* m, gfx::DrawSettings&) { tell("places %d", int(m->m_cull), 0, 0); }
void set_texture_moves(Drawer&, const Material* m, gfx::DrawSettings&) { tell("moves %d", int(m->m_cull), 0, 0); }
}  // namespace msr::game

namespace {
template <class T> struct Made {   // one of ours of which only some members are looked at
    alignas(T) unsigned char room[sizeof(T)]{};
    T* operator->() { return reinterpret_cast<T*>(room); }
    T& operator*() { return *reinterpret_cast<T*>(room); }
};
struct MadeMaterial { Made<Material> material; resource::ModelMaterial from{}; resource::TextureSettings settings[3]{}; };
struct World {
    std::map<const MaterialGiven*, MadeMaterial> materials;
    std::map<const MeshGiven*, Made<ObjectMesh>> meshes;
    std::deque<ObjectMeshId> ids;

    // The colors' bytes: those that a material has two or three of go by reds, greens and blues.
    static void bytes(const MaterialGiven& g, Material& m, bool back) {
        auto both = [&](const uint8_t& theirs, uint8_t& ours) { back ? void(const_cast<uint8_t&>(theirs) = ours) : void(ours = theirs); };
        for (int i = 0; i < 3; ++i) both(g.m_bytes[i], m.m_light10_bytes[i]), both(g.m_bytes[3 + i], m.m_light1C_bytes[i]), both(g.m_bytes[6 + i], m.m_light28_bytes[i]);
        for (int part = 0; part < 3; ++part) for (int i = 0; i < 2; ++i) both(g.m_bytes[9 + part * 2 + i], m.m_light38_bytes[i][part]);
        for (int part = 0; part < 4; ++part) for (int i = 0; i < 3; ++i) both(g.m_bytes[15 + part * 3 + i], m.m_mix_bytes[i][part]);
    }
    Material* material(const MaterialGiven* g) {
        if (!g) return nullptr;
        auto [at, fresh] = materials.try_emplace(g);
        MadeMaterial& made = at->second;
        Material& m = *made.material;
        if (!fresh) return &m;
        m.m_from = &made.from;
        std::memcpy(made.from.colors.light38, g->m_from->light38, sizeof g->m_from->light38);
        std::memcpy(made.from.colors.mix, g->m_from->mix, sizeof g->m_from->mix);
        for (int i = 0; i < 2; ++i) m.m_light38[i] = g->m_light38[i] == g->m_from->light38[i] ? made.from.colors.light38[i] : g->m_light38[i];
        for (int i = 0; i < 3; ++i) m.m_mix[i] = g->m_mix[i] == g->m_from->mix[i] ? made.from.colors.mix[i] : g->m_mix[i];
        for (int i = 0; i < 3; ++i) {
            if (!g->m_textures[i]) continue;
            made.settings[i].wrap_t = g->m_textures[i]->m_wrap_t, made.settings[i].wrap_s = g->m_textures[i]->m_wrap_s;
            m.m_textures[i] = &made.settings[i], m.m_pictures[i] = g->m_textures[i]->m_texture;
        }
        bytes(*g, m, false);
        m.m_shader = g->m_shader, m.m_cull = g->m_cull;
        resource::MaterialState& s = m.m_state;
        s.alpha_compare = g->m_alpha_compare, s.depth_compare = g->m_depth_compare, s.light_strength = g->m_light_strength, s.flags = g->m_flags, s.blend = g->m_blend;
        std::memcpy(s.blending, g->m_blending->m_numbers, 12);
        std::memcpy(s.stencil_operations, g->m_stencil, 12);
        std::memcpy(s.stencil_compare, g->m_stencil + 3, 12);
        const uint8_t* const on = g->m_switches;
        s.lit = on[0], s.alpha_test = on[1], s.depth_test = on[2], s.depth_write = on[3], s.stencil = on[4], m.m_corner_lights = on[6];
        if (g->m_kept_state) m.m_kept_state = std::make_unique<DrawState>();
        if (g->m_kept_textures) m.m_kept_textures = std::make_unique<TextureStates>();
        return &m;
    }
    ObjectMesh* mesh(const MeshGiven* g) {
        if (!g) return nullptr;
        auto [at, fresh] = meshes.try_emplace(g);
        ObjectMesh& m = *at->second;
        if (!fresh) return &m;
        m.m_vertices = g->m_vertices;
        for (uint32_t i = 0; i < g->m_count; ++i) {
            const PartGiven& p = g->m_parts[i];
            ObjectPart& part = m.m_parts.emplace_back();
            part.m_rows.resize(p.m_count);
            std::memcpy(part.m_rows.data(), p.m_rows, p.m_count * sizeof(JointRows));
            part.m_indices = p.m_indices;
            part.m_joints_each = p.m_joints_each;
        }
        return &m;
    }
    ObjectNode node(const NodeGiven& g) { 
        ObjectMeshId* id = nullptr;
        if (g.m_id) id = &ids.emplace_back(), id->m_shown = g.m_id->m_shown;
        return {mesh(g.m_mesh), material(g.m_material), id, 0, g.m10, g.m11};
    }

    void begin(Drawer& drawer) {
        alignas(ShaderList) static unsigned char list[sizeof(ShaderList)];
        g_shader_list = reinterpret_cast<ShaderList*>(list);
        drawer.m_material = material(reinterpret_cast<const MaterialGiven*>(drawer.m_material));
    }
    void end(Drawer& drawer) {                        // what changed goes back into what the test gave
        for (auto& [g, made] : materials) {
            bytes(*g, *made.material, true);
            const_cast<MaterialGiven*>(g)->m_kept_state = made.material->m_kept_state != nullptr;
            const_cast<MaterialGiven*>(g)->m_kept_textures = made.material->m_kept_textures != nullptr;
            if (drawer.m_material == &*made.material) drawer.m_material = reinterpret_cast<const Material*>(g);
            made.material->m_kept_state.reset(), made.material->m_kept_textures.reset();
        }
        for (auto& [g, made] : meshes) made->m_parts.~vector();
    }
};
}  // namespace

void msr::draw_given_object(const ItemGiven* item) {
    World world;
    Drawer& drawer = *g_drawer;
    world.begin(drawer);
    const ObjectGiven& g = *item->m_object;
    Made<ModelObject> object;
    object->m40 = g.m_place;
    for (size_t i = 0; i < g.m_count; ++i) object->m_nodes.push_back(world.node(g.m_nodes[i]));
    const ObjectNode one = item->m_node ? world.node(*item->m_node) : ObjectNode();
    draw_object(drawer, *object, item->m_node ? &one : nullptr);
    drawer.m_object_place = &g.m_place;
    object->m_nodes.~vector();
    world.end(drawer);
}

void msr::draw_given_cover(const CoverEntryGiven* entry, bool (*asked)()) {
    is_there = asked;
    World world;
    Drawer& drawer = *g_drawer;
    world.begin(drawer);
    const CoverGiven& g = *entry->m_cover;
    std::deque<Made<ModelObject>> objects(g.m_count);
    ModelCover cover;
    cover.m_material = world.material(g.m_material);
    for (uint32_t i = 0; i < g.m_count; ++i) {
        const ObjectGiven& its = *g.m_covered[i].m_object;
        for (size_t n = 0; n < its.m_count; ++n) objects[i]->m_nodes.push_back(world.node(its.m_nodes[n]));
        objects[i]->m40 = its.m_place;
        cover.m_covered.push_back({&*objects[i], StringId()});
    }
    const Matrix* const was = drawer.m_object_place;
    draw_cover(drawer, cover);
    for (uint32_t i = 0; i < g.m_count; ++i)
        if (drawer.m_object_place != was && drawer.m_object_place == &objects[i]->m40) drawer.m_object_place = &g.m_covered[i].m_object->m_place;
    for (auto& object : objects) object->m_nodes.~vector();
    world.end(drawer);
}

void msr::draw_given_node(Drawer& drawer, const NodeGiven& given, bool only_mesh, bool without_fog) {
    World world;
    world.begin(drawer);
    draw_node(drawer, world.node(given), only_mesh, without_fog);
    world.end(drawer);
}

Matrix msr::g_no_place;
void msr::draw_given_particles(Drawer& drawer, const ParticlesGiven* given) {
    World world;
    world.begin(drawer);
    draw_particles(drawer, world.node(*given->m_node));
    drawer.m_object_place = &g_no_place;
    world.end(drawer);
}
void msr::draw_given_billboards(Drawer& drawer, const PicturesGiven* given, bool twice) {
    World world;
    world.begin(drawer);
    const Matrix* const was = drawer.m_object_place;
    draw_billboards(drawer, world.node(*given->m_node), twice);
    if (drawer.m_object_place != was) drawer.m_object_place = &g_no_place;
    world.end(drawer);
}
