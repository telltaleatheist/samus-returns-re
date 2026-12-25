#include "game/graphics/billboards.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "crt/arm_float.h"
#include "game/math/unit.h"

namespace msr::game {

using crt::canonical;

namespace {

// The ways up and to the right after each of the 256 turns. @ 0x001E94F4, the table 0x00777CA8
struct Axes {
    Vector3 up, right;
};
const std::array<Axes, 256>& axes() {
    static const std::array<Axes, 256> all = [] {
        std::array<Axes, 256> made;
        for (int i = 0; i < 256; ++i) {
            const Matrix turn = turn_about_z(float(i) * 0x1.921fb6p+2f * 0x1p-8f);
            made[size_t(i)] = {turned(turn, {0, 1, 0}), turned(turn, {1, 0, 0})};
        }
        return made;
    }();
    return all;
}

}  // namespace

BillboardItem::BillboardItem() : DrawnItem{kBillboardItem, 1, nullptr} {}

void BillboardItem::set_adds(bool adds) { m_blend[0] = 0, m_blend[1] = 6, m_blend[2] = adds ? 1 : 7; }

void BillboardItem::set_mix_color(uint32_t which, const float (&color)[4]) { std::copy_n(color, 4, m_mix[which]); }

void BillboardItem::give(const Billboard* all, uint32_t count) {
    if ((m_count == 0 && count == 0) || m_room == 0) return;
    m_all = all;
    m_count = std::min(count, m_room);
    m_given = true;
}

// 0x005872D8, less its other way to fill (+0x2AC is 1, with room for ten times as many), which no beam uses that is ported.
void BillboardItem::fill() {
    if (m_room != 0 && !m_given) return;
    m_in_use ^= 1;
    std::vector<BillboardCorner>& corners = m_corners[m_in_use];
    corners.clear();
    if (m_room == 0) return;
    m_given = false;
    float whole[4];
    std::transform(m_color, m_color + 4, whole, unit);
    for (const Billboard* each = m_all; each != m_all + m_count; ++each) {
        if (each->m_across == 0 || each->m_up == 0) continue;
        BillboardCorner corner{{}, {0, 0, 1}, {}, {}};
        for (int i = 0; i < 4; ++i) corner.m_color[i] = unit(canonical(each->m_color[i] * whole[i]));
        const float across = std::fabs(float(each->m_across)) * m_times, up = std::fabs(float(each->m_up)) * m_times;
        const Axes& way = axes()[each->m_turn];
        float left = m_part[0] * float(each->m_column), right = m_part[0] * float(each->m_column + 1);
        float top = m_part[1] * float(each->m_row), bottom = m_part[1] * float(each->m_row + 1);
        if (each->m_across < 0) std::swap(left, right);
        if (each->m_up < 0) std::swap(top, bottom);
        const auto add = [&](float x, float y, float u, float v) {
            const Vector3& at = each->m_at;
            corner.m_at = m_turned ? Vector3{canonical(at.x + way.right.x * x + way.up.x * y), canonical(at.y + way.right.y * x + way.up.y * y),
                                             canonical(at.z + way.right.z * x + way.up.z * y)}
                                   : Vector3{canonical(at.x + x), canonical(at.y + y), canonical(at.z + 0.0f)};
            corner.m_on_texture[0] = u, corner.m_on_texture[1] = v;
            corners.push_back(corner);
        };
        add(-across, -up, left, bottom), add(-across, up, left, top), add(across, up, right, top), add(across, -up, right, bottom);
    }
}

void BillboardsInPass::step(float) {
    if (!m_on) return;
    if (m_moved) m_bounds.set_center(m_place.place()), m_moved = false;
    if (m_refilled) m_item->fill(), m_refilled = false;
}

void BillboardsInPass::set_can_be_unseen(bool can) {
    if (m_can_be_unseen == can) return;
    m_can_be_unseen = can;
    if (!can) make_ready(true);
}

}  // namespace msr::game
