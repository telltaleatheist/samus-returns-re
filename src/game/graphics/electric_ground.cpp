#include "game/graphics/electric_ground.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/string_id.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/math/unit.h"

namespace msr::game {

using crt::canonical;

namespace {

std::unique_ptr<HeldBillboards> hold(const char* texture, float across, float up, float times, const float (&second)[4]) {
    if (!g_shader_list || !g_frame_drawing) return nullptr;
    std::unique_ptr<HeldBillboards> made(hold_billboards(StringId(texture), kPassWorld));
    if (!made) return nullptr;                         // FIX (A): the original goes on without it
    BillboardItem& item = *made->m_object.m_item;
    made->m_object.set_on(false);
    made->m_object.set_can_be_unseen(false);
    item.set_room(ElectricGround::kMost);
    item.set_adds(true);
    item.m_piece[0] = across, item.m_piece[1] = up;
    item.m_times = times;
    item.set_mix_color(1, second);
    return made;
}

}  // namespace

ElectricGround::ElectricGround() = default;
ElectricGround::~ElectricGround() = default;

void ElectricGround::use() {
    if (m_uses++ >= 1) return;
    m_taken = false;
    m_shown = hold("system/fx/textures/clipray.bctex", 1, 0.125f, 1, {0.5f, 0.5f, 0.5f, 1});
    if (m_shown) {
        m_shown->m_object.m_item->set_mix_color(2, {1, 1, 1, 0.5f});
        m_shown->m_object.m_item->m_turned = m_shown->m_object.m_item->m_twice = true;
    }
    m_shown_glow = hold("system/fx/textures/glow.bctex", 1, 1, 1.5f, {0, 0, 0, 1});
    for (Billboard& each : m_sparks) {
        crt::random();                                 // a number that the original draws and doesn't use
        each.m_column = 0;
        each.m_row = static_cast<uint8_t>((crt::random() & 0x7FFF) % 7);
    }
}

void ElectricGround::drop() {
    if (m_uses <= 0 || --m_uses != 0) return;
    m_taken = false;
    m_shown.reset(), m_shown_glow.reset();
    m_count = 0;
}

void ElectricGround::show(float scale, const std::vector<Vector3>& places, const float (&color)[4]) {
    m_count = std::min(uint32_t(places.size()), kMost);
    const float size = canonical(scale * 30.0f);
    for (uint32_t i = 0; i < m_count; ++i) {
        Billboard &spark = m_sparks[i], &glow = m_glows[i];
        const float more = canonical(canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f) * 2.0f);
        spark.m_at = places[i];
        spark.m_turn = static_cast<uint8_t>((crt::random() & 0x7FFF) % 255);
        spark.m_across = spark.m_up = static_cast<int8_t>(crt::to_s32(canonical(size * canonical(1.0f + more))));
        std::transform(color, color + 4, spark.m_color, unit);
        glow = spark;
        glow.m_column = glow.m_row = 0;
        glow.m_color[3] = 0.1f;
    }
    if (m_shown) m_shown->m_object.m_item->m_twice = false, m_shown->m_object.set_on(true);
    if (m_shown_glow) m_shown_glow->m_object.set_on(true);
}

void ElectricGround::hide() {
    m_count = 0;
    if (m_shown) m_shown->m_object.set_on(false);
    if (m_shown_glow) m_shown_glow->m_object.set_on(false);
}

void ElectricGround::step() {
    if (m_count == 0) return;
    for (uint32_t i = 0; i < m_count; ++i) m_sparks[i].m_row = (m_sparks[i].m_row + 1) & 7;
    if (m_shown) m_shown->give(m_sparks.data(), m_count);
    if (m_shown_glow) m_shown_glow->give(m_glows.data(), m_count);
}

void add_places(float z, float scale, const Vector2* corners, uint32_t count, std::vector<Vector3>& to) {
    const float apart = canonical(scale * 35.0f), enough = canonical(apart * apart);
    const auto add = [&](const Vector2& at) { if (to.size() < ElectricGround::kMost) to.push_back({at.x, at.y, z}); };
    Vector2 last{0, 0};
    for (uint32_t i = 1; i < count; ++i) {
        Vector2 at = corners[i - 1];
        last = corners[i];
        Vector2 way{canonical(last.x - at.x), canonical(last.y - at.y)};
        if (const float length = std::sqrt(canonical(canonical(way.x * way.x) + canonical(way.y * way.y))); length != 0) way = {canonical(way.x / length), canonical(way.y / length)};
        add(at);
        const auto left = [&] {
            const float x = canonical(at.x - last.x), y = canonical(at.y - last.y);
            return canonical(canonical(x * x) + canonical(y * y));
        };
        while (enough < left()) {                      // FIX (A): for a NaN the original goes on forever
            at = {canonical(at.x + canonical(way.x * apart)), canonical(at.y + canonical(way.y * apart))};
            add(at);
        }
    }
    add(last);
}

}  // namespace msr::game
