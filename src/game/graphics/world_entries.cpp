#include "game/graphics/world_entries.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/billboards.h"
#include "game/graphics/cover_in_pass.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/fog.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/lights.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_corners.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/texture_units.h"

namespace msr::game {

using crt::canonical;

WorldEntries g_world_entries;

namespace {

// How far away, from 0 to 1: 1000 is added, tens are dropped, and a million or so is 1.
float farness(const Vector3& at, const Vector3& eye) {
    const float x = at.x - eye.x, y = at.y - eye.y, z = at.z - eye.z;
    const float far = 1000.0f + std::sqrt(x * x + y * y + z * z) * 0.01f;
    const float part = canonical(std::trunc(far * 0.1f) * 10.0f * 0x1.0c6f8cp-20f);
    return std::bit_cast<int32_t>(part) > 0x3F800000 ? 1.0f : part;   // compared as whole numbers: one that is no number counts as 1
}

}  // namespace

uint32_t order_key(KeyWay way, uint32_t drawn_flags, uint32_t order, uint32_t group, uint8_t shader, uint16_t material, const Vector3& at, const Vector3& eye) {
    const bool see_through = drawn_flags == 2 || drawn_flags == 4 || drawn_flags == 8 || drawn_flags == 0xE;
    const uint32_t first = uint32_t(see_through) << 30;
    if (way == KeyWay::kFarFirstInGroups) way = group != 0 ? KeyWay::kFarFirst : KeyWay::kByMaterial;
    switch (way) {
        case KeyWay::kNearFirst: return first | (order & 0xFF) << 22 | (group & 0x3F) << 16 | crt::to_u32(farness(at, eye) * 65535.0f);
        case KeyWay::kFarFirst: return first | (order & 0xFF) << 22 | (group & 0x3F) << 16 | crt::to_u32((1.0f - farness(at, eye)) * 65535.0f);
        case KeyWay::kByMaterial: return first | uint32_t(shader) << 16 | material;
        default: return first;
    }
}

namespace {

uint32_t key_of(const WorldEntry& entry, KeyWay way, uint32_t drawn_flags, const Vector3& at, const Vector3& eye) {
    const Material& material = *entry.m_material;
    const int32_t shader = material.m_shader ? material.m_shader->m_number : 0;   // FIX (A): the original reads through null
    return order_key(way, drawn_flags, entry.m_node->m0C, material.m_state.mAC, uint8_t(shader), uint16_t(material.m_number), at, eye);
}

}  // namespace

void WorldEntries::clear() { m_count = m_solid_count = m_see_through_count = m_order_count = m_solid_repeated.m_count = m_see_through_repeated.m_count = 0; }

void WorldEntries::add(const DrawnItem& item, const CameraView& camera) {
    if (item.m_kind == kBillboardItem) {
        const auto& pictures = *reinterpret_cast<const BillboardItem*>(item.m_holder);
        const ObjectNode& node = pictures.m_node;
        if (pictures.m_count != 0 && shows(node))
            add({8, nullptr, node.m_material->m_state.flags, &node, node.m_material, 0xFFFFFFFF, nullptr, pictures.m_twice ? EntryWay::kBillboardsTwice : EntryWay::kBillboards, false});
        return;
    }
    if (item.m_kind == kEffectItem && item.m_part == CoverItem::kPart) {
        ModelCover& cover = reinterpret_cast<CoverItem*>(item.m_holder)->m_cover;
        const auto is_seen = [](float part) { return part > 0.001f; };
        if (!cover.m_covered.empty() && std::any_of(cover.m_material->m_mix[0], cover.m_material->m_mix[0] + 4, is_seen))
            add({6, &cover, cover.m_material->m_state.flags, nullptr, nullptr, 0, nullptr, EntryWay::kCover, false});
        return;
    }
    if (item.m_kind == kEffectItem) {
        const auto& holder = *reinterpret_cast<const EffectItem*>(item.m_holder);
        if (!holder.effect()) return;   // FIX (A): the original reads through null
        ParticleSystem& effect = *holder.effect();
        if (item.m_part != EffectItem::kPart || !effect.m_alive || !effect.m_seen) return;
        if (!holder.m_stays) fill_corners(effect, camera.m_ahead);
        for (const ObjectNode& node : effect.m_nodes)
            if (shows(node) && node.m_mesh->m_vertices && node.m_mesh->m_parts[0].m_indices)   // the last: 0x005DF44C
                add({5, nullptr, effect.m_flags, &node, node.m_material, 0xFFFFFFFF, nullptr, EntryWay::kParticles, false});
        return;
    }
    if (item.m_kind != kModelItem) return;
    ModelObject& object = *reinterpret_cast<const DrawnModel*>(item.m_holder)->model();
    for (const ObjectNode& node : object.m_nodes) {
        if (!shows(node) || !node.m_material) continue;   // FIX (A): the original reads a material's flags through null
        add({0, &object, node.m_material->m_state.flags, &node, node.m_material, 0xFFFFFFFF, &object.m40, EntryWay::kModel, true, item.m_beside && g_points_beside != 0});
    }
}

void WorldEntries::add(const WorldEntry& entry) {
    if (m_count == kRoom) return;   // FIX (A): the original writes on past its room
    WorldEntry& its = m_all[m_count++] = entry;
    if (its.m_flags & 1) m_solid[m_solid_count++] = &its;
    if (its.m_flags & 0xE) m_see_through[m_see_through_count++] = &its;
}

void WorldEntries::add_repeated(PoolItem* const* seen, uint32_t count) {
    count = std::min(count, 300u);
    for (uint32_t first = 0, next; first < count; first = next) {
        for (next = first + 1; next < count && seen[next]->m_owner == seen[first]->m_owner;) ++next;
        for (const ObjectNode& node : static_cast<const DrawnModel*>(seen[first]->m_owner)->model()->m_nodes) {
            if (!node.m_material) continue;   // FIX (A): the original reads its flags through null
            RepeatedEntries& to = node.m_material->m_state.flags == 1 ? m_solid_repeated : m_see_through_repeated;
            for (uint32_t i = first; i < next && to.m_count < to.kRoom; ++i) to.m_all[to.m_count++] = {&node, &seen[i]->m_place};
        }
    }
}

void WorldEntries::order_solid(uint32_t drawn_flags) {
    const Vector3 nowhere{0, 0, 0};
    m_order_count = 0;
    for (uint32_t i = 0; i < m_solid_count; ++i) {
        WorldEntry* const entry = m_solid[i];
        if (entry->m_node && entry->m_key) entry->m_key = key_of(*entry, KeyWay::kByMaterial, drawn_flags, nowhere, nowhere);
        m_order[m_order_count++] = entry;
    }
    sort_all();
}

void WorldEntries::order_see_through(uint32_t drawn_flags, const Vector3& eye) {
    m_order_count = 0;
    for (uint32_t i = 0; i < m_see_through_count; ++i) {
        WorldEntry* const entry = m_see_through[i];
        if (entry->m_node && entry->m_key) {
            const ObjectMesh* const mesh = entry->m_node->m_mesh;
            Vector3 at = mesh ? mesh->m_middle_in_model : Vector3{0, 0, 0};   // FIX (A): the original reads through null
            if (entry->m_place) at = placed(*entry->m_place, at);
            entry->m_key = key_of(*entry, KeyWay::kFarFirst, drawn_flags, at, eye);
        }
        m_order[m_order_count++] = entry;
    }
    sort_all();
}

void WorldEntries::sort_all() {
    WorldEntry** const end = m_order + m_order_count;
    WorldEntry** const beside = std::stable_partition(m_order, end, [](const WorldEntry* each) { return !each->m_beside; });
    sort(0, int32_t(beside - m_order) - 1);
    if (beside == end) return;
    sort(int32_t(beside - m_order), int32_t(m_order_count) - 1);
    std::inplace_merge(m_order, beside, end, [](const WorldEntry* a, const WorldEntry* b) { return a->m_key < b->m_key; });
}

void WorldEntries::sort(int32_t first, int32_t last) {
    while (first < last) {
        const int32_t steps = last - first;
        if (steps < g_draw_defaults.m_short_run) {
            for (int32_t done = 0; done < steps; ++done)
                for (int32_t i = first; i < last - done; ++i)
                    if (m_order[i]->m_key > m_order[i + 1]->m_key) std::swap(m_order[i], m_order[i + 1]);
            return;
        }
        const uint32_t middle = m_order[(first + last) / 2]->m_key;
        int32_t up = first, down = last;
        do {
            while (m_order[up]->m_key < middle) ++up;
            while (m_order[down]->m_key > middle) --down;
            if (up <= down) std::swap(m_order[up++], m_order[down--]);
        } while (up <= down);
        if (first < down) sort(first, down);
        first = up;
    }
}

namespace {

void begin_drawing(Drawer& drawer, uint32_t flags) {
    drawer.m_drawn_flags = flags;
    drawer.m_material = nullptr;
    g_draw_defaults.m_same_materials = 0;
    drop_kept_textures();
    drop_kept_state();
    set_flat(drawer, false, false);
}

void draw_in_order(Drawer& drawer, const WorldEntries& entries) {
    for (uint32_t i = 0; i < entries.m_order_count; ++i) {
        const WorldEntry& entry = *entries.m_order[i];
        if (entry.m_way == EntryWay::kModel)
            draw_object(drawer, *static_cast<const ModelObject*>(entry.m_drawn), entry.m_node);
        else if (entry.m_way == EntryWay::kCover)
            draw_cover(drawer, *static_cast<ModelCover*>(entry.m_drawn));
        else if (entry.m_way == EntryWay::kParticles)
            draw_particles(drawer, *entry.m_node);
        else
            draw_billboards(drawer, *entry.m_node, entry.m_way == EntryWay::kBillboardsTwice);
    }
    drop_kept_textures();
    drop_kept_state();
}

}  // namespace

void draw_repeated(Drawer& drawer, const RepeatedEntries& entries) {
    if (entries.m_count == 0) return;
    if (drawer.m_fog) set_fog(true);
    const ObjectNode* last = nullptr;
    for (uint32_t i = 0; i < entries.m_count; ++i) {
        const auto& [node, place] = entries.m_all[i];
        if (node == last) {
            draw_mesh_again(drawer, *place);
            continue;
        }
        drawer.m_object_place = place;
        if (drawer.m_sets_materials) {
            if (drawer.m_material == node->m_material) ++g_draw_defaults.m_same_materials;
            else set_material(drawer, *node->m_material, false);
        }
        if (node->m_mesh) draw_mesh(drawer, *node->m_mesh, true, true);   // FIX (A): the original reads through null
        last = drawer.m_shader ? node : nullptr;
    }
}

void draw_solid(Drawer& drawer, WorldEntries& entries) {
    if (entries.m_solid_count == 0) return;
    begin_drawing(drawer, 1);
    entries.order_solid(drawer.m_drawn_flags);
    draw_repeated(drawer, entries.m_solid_repeated);
    draw_in_order(drawer, entries);
}

void draw_see_through(Drawer& drawer, WorldEntries& entries) {
    if (entries.m_see_through_count == 0) return;
    begin_drawing(drawer, 0xE);
    entries.order_see_through(drawer.m_drawn_flags, drawer.m_camera->m_matrices->m_eye);
    draw_repeated(drawer, entries.m_see_through_repeated);
    draw_in_order(drawer, entries);
}

void draw_world(Drawer& drawer, const CameraView& camera, const PassView& view, const List<DrawnLight*>& lights, const List<DrawnItem*>& depth_first, DrawnItem* const* items,
                uint32_t count) {
    begin_view(drawer, view);
    g_world_entries.clear();
    clear_screen(drawer);
    const KeptBeside kept(items, count, g_large_items ? g_large_items->m_seen : nullptr, g_large_items ? g_large_items->m_seen_count : 0, g_large_items ? g_large_items->m_beside_count : 0);
    if (depth_first.size() != 0) {
        draw_depth_alone(drawer, true);
        set_camera(drawer, camera);
        for (const DrawnItem* const each : depth_first)   // 0x0058A2D0
            if (each->m_part) g_world_entries.add(*each, camera);
        draw_solid(drawer, g_world_entries);              // 0x0058CE2C
        draw_depth_alone(drawer, false);
    }   // they stay among the entries, and are drawn once more with the solid ones: nothing of them is nearer then
    set_camera(drawer, camera);
    choose_lights(drawer, lights, g_told);
    for (uint32_t i = 0; i < count; ++i)   // 0x0058A1C4
        if (items[i]->m_part) g_world_entries.add(*items[i], camera);
    if (g_large_items) {
        g_world_entries.add_repeated(g_large_items->m_seen, g_large_items->m_seen_count);
        g_world_entries.add_repeated(g_large_items->m_seen + g_large_items->m_seen_count, g_large_items->m_beside_count);
    }
    draw_solid(drawer, g_world_entries);
    draw_see_through(drawer, g_world_entries);
    end_view(drawer);
}

}  // namespace msr::game
