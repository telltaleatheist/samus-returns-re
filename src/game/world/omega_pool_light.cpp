#include "game/world/omega_pool_light.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/string_id.h"
#include "game/collision/plane.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/shared_effects.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr uint32_t kFrames = 7;

float by_chance() { return canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f); }

std::unique_ptr<HeldBillboards> hold(const char* texture, float across, float up) {
    if (!g_shader_list || !g_frame_drawing) return nullptr;
    std::unique_ptr<HeldBillboards> made(hold_billboards(StringId(texture), kPassWorld));
    if (!made) return nullptr;                       // FIX (A): the original goes on without it
    BillboardItem& item = *made->m_object.m_item;
    made->m_object.set_on(true);
    made->m_object.set_can_be_unseen(false);
    item.set_room(OmegaPoolLight::kMost);
    item.set_adds(true);
    item.m_piece[0] = across, item.m_piece[1] = up;
    return made;
}

}  // namespace

OmegaPoolLight::Place::Place() {
    m_size = canonical(by_chance() + 0.5f);
    m_faster = canonical(by_chance() * 0.2f);
    m_depth = canonical(-50.0f + canonical(by_chance() * 100.0f));
}

OmegaPoolLight::OmegaPoolLight() {
    m_shown_flames = hold("system/fx/textures/firefloorlargeloop_rgba.bctex", 0.5f, 0.125f);
    if (m_shown_flames) {
        m_shown_flames->m_object.m_item->m_twice = true;
        m_shown_flames->m_object.m_item->set_mix_color(2, {1, 1, 1, 0.5f});
    }
    m_shown_glows = hold("system/fx/textures/glow.bctex", 1, 1);
    if (m_shown_glows) m_shown_glows->m_object.m_item->set_mix_color(1, {0, 0, 0, 1});
    for (uint32_t i = 0; i < kMost; ++i) {
        crt::random();                               // a number that the original draws and doesn't use
        m_flames[i].m_row = static_cast<uint8_t>((crt::random() & 0x7FFF) % kFrames);
        constexpr float kRed[4] = {1.0f, 0.1f, 0.0f, 0.3f};
        std::ranges::copy(kRed, m_glows[i].m_color);
    }
}

OmegaPoolLight::~OmegaPoolLight() = default;

void OmegaPoolLight::spread(const Vector3& from, const Vector2& to) {
    constexpr float kApart = 50.0f, kEach = 0.02f;
    const float far = canonical(canonical(std::fabs(canonical(from.x - to.x)) + std::fabs(canonical(from.y - to.y))) + std::fabs(from.z));
    const int32_t many = crt::to_s32(canonical(canonical(far * kEach) + 0.5f));
    m_count = std::min(uint32_t(std::max(many, 0)), kMost);
    float x = from.x;
    for (uint32_t i = 0; i < m_count; ++i) {
        m_places[i].m_at = {x, from.y, from.z};
        x = canonical(x + kApart);
    }
}

void OmegaPoolLight::step(bool on, bool ends, float speed) {
    static const StringId kEnds("actors/characters/omega/fx/plasmapoolend.bcptl");   // @ 0x007370E8
    constexpr float kGrows = 0.1f, kHardly = 0.001f, kWide = 100.0f, kHigh = 50.0f, kInFront = 100.0f, kGlows = 0.3f;
    bool all_out = true;
    for (uint32_t i = 0; i < m_count; ++i) {
        Place& place = m_places[i];
        Billboard &flame = m_flames[i], &glow = m_glows[i];
        const float by = canonical(place.m_faster + kGrows), wanted = on ? 1.0f : 0.0f;
        float grown = wanted;
        if (plane::whole(by) < plane::whole(1.0f)) grown = by >= 0 ? canonical(canonical(place.m_grown * canonical(1.0f - by)) + canonical(wanted * by)) : place.m_grown;
        place.m_grown = grown;
        if (on || !(canonical(grown - kHardly) <= 0 && canonical(grown + kHardly) >= 0)) all_out = false;
        flame.m_across = static_cast<int8_t>(crt::to_s32(kWide));
        flame.m_up = static_cast<int8_t>(crt::to_s32(canonical(canonical(kHigh * place.m_size) * grown)));
        flame.m_at = {place.m_at.x, canonical(place.m_at.y + float(flame.m_up)), canonical(canonical(place.m_at.z + place.m_depth) + kInFront)};
        flame.m_color[3] = on ? 1.0f : canonical(canonical(grown * grown) * grown);
        glow.m_across = flame.m_across, glow.m_up = flame.m_up, glow.m_at = flame.m_at;
        glow.m_color[3] = on ? kGlows : canonical(grown * grown);
        if (++place.m_steps & 1) continue;
        flame.m_column ^= 1;
        if (flame.m_column == 0) flame.m_row = static_cast<uint8_t>((flame.m_row + 1) % kFrames);
    }
    const Vector3 first = m_places[0].m_at, last = m_places[m_count ? m_count - 1 : 0].m_at;   // FIX (A): without any the original reads before them
    if (all_out) m_count = 0;
    if (ends) {
        const auto middle = [](float a, float b) { return canonical(canonical(a + b) * 0.5f); };
        shared_effects().fire(kEnds, {middle(first.x, last.x), middle(first.y, last.y), middle(first.z, last.z)}, {0, 0, 0}, speed, {1, 1, 1});
    }
    if (m_shown_flames) m_shown_flames->give(m_flames.data(), m_count);
    if (m_shown_glows) m_shown_glows->give(m_glows.data(), m_count);
}

}  // namespace msr::game
