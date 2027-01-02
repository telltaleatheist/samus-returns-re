#include "game/graphics/world_drawer.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/cover_in_pass.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/mesh_drawing.h"
#include "game/graphics/world_entries.h"

namespace msr::game {

using crt::canonical;

void WorldItemDrawer::start() { m_drawer = g_drawer; }

void WorldItemDrawer::set_fog(const float (&color)[4], float start, float end) {
    std::copy_n(color, 4, m_fog_color);
    m_fog_start = start;
    m_fog_end = end;
}

void WorldItemDrawer::tell_effect(EffectNumber which, const float (&value)[4]) {
    const Vector3 all{value[0], value[1], value[2]};
    switch (which) {
        case EffectNumber::kOn: m_effects_on = std::bit_cast<int32_t>(value[0]) > 0x3DCCCCCD; break;   // 0.1, compared as whole numbers
        case EffectNumber::kWhich:
            m_bloom_on = value[0] > 0.5f && value[0] < 1.5f;
            m_phase_drift_on = value[0] > 1.5f && value[0] < 2.5f;
            break;
        case EffectNumber::kBloomColor: m_bloom_color = all; break;
        case EffectNumber::kColorFactor: m_color_factor = all; break;
    }
}

void WorldItemDrawer::draw(const PassLook& look, const CameraView* view, DrawnItem* const* items, uint32_t count) {
    if ((!m_draws_always && g_draw_defaults.m_off) || count == 0) return;
    choose_screen(m_screen == 1 ? 2 : 0);
    m_camera = view;
    set_camera(*m_drawer, *view);
    sort_items(items, count);
    draw_pass(look);
}

static bool writes_depth_over_models(const DrawnItem& item) {
    if (item.m_kind != kEffectItem || item.m_part != CoverItem::kPart || !item.m_holder) return false;
    const Material* const material = reinterpret_cast<const CoverItem*>(item.m_holder)->m_cover.m_material;
    return material && material->m_state.depth_write;   // FIX (A): the original reads through null
}

void WorldItemDrawer::sort_items(DrawnItem* const* items, uint32_t count) {
    m_lights.clear();
    m_drawn.clear();
    m_depth_first.clear();
    for (uint32_t i = 0; i < count; ++i) {
        if (writes_depth_over_models(*items[i])) m_depth_first.append(items[i]);
        else if (items[i]->m_kind == kModelItem || items[i]->m_kind == kBillboardItem || items[i]->m_kind == kEffectItem) m_drawn.append(items[i]);
        if (items[i]->m_kind == kLightItem) m_lights.append(reinterpret_cast<DrawnLight*>(items[i]->m_holder));
    }
}

void WorldItemDrawer::draw_pass(const PassLook& look) {
    Drawer& drawer = *m_drawer;
    for (int i = 0; i < 3; ++i) drawer.m_fog_color[i] = canonical(m_fog_color[i] * drawer.m_picture_colors[0][4]);
    drawer.m_fog_start = m_fog_start;
    drawer.m_fog_end = m_fog_end;
    drawer.m_fog = m_fog;
    drawer.m8C54 = m_fog_reach <= 0.1f ? 0.1f : m_fog_reach >= 10.0f ? 10.0f : m_fog_reach;   // 0x00589314
    drawer.m_clears_color = look.clears_color;
    drawer.m_clears_depth = look.clears_depth;
    drawer.m_clear_depth = look.clear_depth;
    if (m_fog) {   // black first, then all is as far away as the fog goes
        set_clear_color(drawer, {0.0f, 0.0f, 0.0f});
        clear_screen(drawer);
        set_clear_color(drawer, drawer.m_fog_color);
    } else {
        set_clear_color(drawer, look.clear_color);
    }

    PassView view = m_picture_view;
    if (m_screen != 1) view.m_width += 2 * g_points_beside;
    draw_world(drawer, *m_camera, view, m_lights, m_depth_first, m_drawn.begin(), m_drawn.size());

    if (m_effects_on && m_bloom_on) g_picture_effects.draw_bloom(drawer, m_bloom_color, m_color_factor);
    if (m_effects_on && m_phase_drift_on) g_picture_effects.draw_phase_drift(drawer);
    drawer.m_fog = false;
    m_camera = nullptr;
}

namespace {

class QuietItemDrawer : public ItemDrawer {
    void draw(const PassLook&, const CameraView*, DrawnItem* const*, uint32_t) override {}
};

}  // namespace

ItemDrawer* make_item_drawer(uint32_t screen, bool world, bool overlay) {
    if (world) return new WorldItemDrawer(screen);
    if (overlay) return new QuietItemDrawer;
    return new FlatItemDrawer(screen);
}

}  // namespace msr::game
