#include "game/graphics/billboards.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

#include "crt/arm_float.h"
#include "game/graphics/shader_list.h"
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

// Two triangles of each picture's four corners. In 0x0013E8CC, where they are the drawer's (+0x8FF8).
const std::vector<uint16_t>& indices() {
    static const std::vector<uint16_t> all = [] {
        std::vector<uint16_t> made;
        for (uint32_t i = 0; i < BillboardItem::kMost; ++i)
            for (const uint32_t corner : {0, 1, 2, 0, 2, 3}) made.push_back(static_cast<uint16_t>(i * 4 + corner));
        return made;
    }();
    return all;
}

const char* const kShader = "mp_billboardmtl00";

}  // namespace

FilledBillboards::~FilledBillboards() {
    free_vertices(m_vertices);
    free_indices(m_indices);
}

BillboardItem::BillboardItem() : DrawnItem{kBillboardItem, 1, reinterpret_cast<ItemHolder*>(this)}, m_node{&m_mesh, &m_material, nullptr} {}

BillboardItem::~BillboardItem() {
    if (m_shader) g_shader_list->give_back(m_shader);
}

void BillboardItem::make_material() {
    m_shader = g_shader_list ? g_shader_list->read_material(kShader) : nullptr;
    m_material.m_shader = m_shader;
    resource::MaterialState& state = m_material.m_state;
    state.depth_compare = 5;
    state.depth_write = 0;
    state.depth_test = 1;
    state.blend = 1;
    m_material.m_cull = 2;
    set_adds(false);
    m_material.m_textures[0] = &m_texture;
    for (uint32_t i = 0; i < 3; ++i) m_material.m_mix[i] = m_mix[i], m_material.take_mix_color(i);
    m_node.m0C = 1;
}

void BillboardItem::set_adds(bool adds) {
    m_blend[0] = 0, m_blend[1] = 6, m_blend[2] = adds ? 1 : 7;
    m_material.m_state.flags = adds ? 8 : 2;
    std::copy_n(m_blend, 3, m_material.m_state.blending);
}

void BillboardItem::set_mix_color(uint32_t which, const float (&color)[4]) {
    std::copy_n(color, 4, m_mix[which]);
    m_material.take_mix_color(which);
}

void BillboardItem::give(const Billboard* all, uint32_t count) {
    if ((m_count == 0 && count == 0) || m_room == 0) return;
    m_all = all;
    m_count = std::min(count, m_room);
    m_given = true;
}

// The sides of a box: its corners by their signs, and the way each side looks. The four long sides are there twice, with the picture turned the other way. The front is as far
// ahead of the picture's place as the box is wide, and the back twice as far behind it and not to be seen: the sides fade towards it. In 0x005872D8
struct BoxSide {
    int8_t corners[4][3];                            // the third: 1 the front, -1 the back
    Vector3 normal;
};
constexpr BoxSide kBox[] = {
    {{{1, -1, -1}, {-1, -1, -1}, {-1, 1, -1}, {1, 1, -1}}, {0, 0, -1}},
    {{{-1, 1, 1}, {1, 1, 1}, {1, 1, -1}, {-1, 1, -1}}, {0, 1, 0}},
    {{{1, -1, -1}, {1, -1, 1}, {-1, -1, 1}, {-1, -1, -1}}, {0, -1, 0}},
    {{{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}}, {-1, 0, 0}},
    {{{1, -1, 1}, {1, -1, -1}, {1, 1, -1}, {1, 1, 1}}, {1, 0, 0}},
    {{{-1, 1, 1}, {-1, 1, -1}, {1, 1, -1}, {1, 1, 1}}, {0, 1, 0}},
    {{{1, -1, -1}, {-1, -1, -1}, {-1, -1, 1}, {1, -1, 1}}, {0, -1, 0}},
    {{{-1, -1, -1}, {-1, 1, -1}, {-1, 1, 1}, {-1, -1, 1}}, {-1, 0, 0}},
    {{{1, -1, 1}, {1, 1, 1}, {1, 1, -1}, {1, -1, -1}}, {1, 0, 0}},
    {{{-1, -1, 1}, {-1, 1, 1}, {1, 1, 1}, {1, -1, 1}}, {0, 0, 1}},
};
constexpr uint32_t kSides = static_cast<uint32_t>(std::size(kBox));

void BillboardItem::set_room(uint32_t count) { m_room = std::min(m_are_boxes ? count * kSides : count, kMost); }

// Boxes leave the last ten pictures' worth of their room empty, so of forty only 39 are seen. @ 0x005872D8
void BillboardItem::fill() {
    if (m_room != 0 && !m_given) return;
    m_in_use ^= 1;
    FilledBillboards& filled = m_filled[m_in_use];
    filled.m_count = 0;
    m_mesh.m_vertices = nullptr, m_mesh.m_parts[0].m_indices = nullptr;
    m_mesh.find_first_use();
    if (m_room == 0) return;
    m_given = false;
    filled.m_corners.resize(size_t{m_room} * 4);   // 0x005870A8
    float whole[4];
    std::transform(m_color, m_color + 4, whole, unit);
    for (const Billboard* each = m_all; each != m_all + m_count; ++each) {
        if (each->m_across == 0 || each->m_up == 0) continue;
        BillboardCorner corner{{}, {0, 0, 1}, {}, {}};
        for (int i = 0; i < 4; ++i) corner.m_color[i] = unit(canonical(each->m_color[i] * whole[i]));
        const float across = std::fabs(float(each->m_across)) * m_times, up = std::fabs(float(each->m_up)) * m_times;
        const Axes& way = axes()[each->m_turn];
        float left = m_piece[0] * float(each->m_column), right = m_piece[0] * float(each->m_column + 1);
        float top = m_piece[1] * float(each->m_row), bottom = m_piece[1] * float(each->m_row + 1);
        if (each->m_across < 0) std::swap(left, right);
        if (each->m_up < 0) std::swap(top, bottom);
        if (m_are_boxes) {
            if (filled.m_count / 4 + kSides >= m_room) break;
            const float ahead = canonical(across * 2.0f), behind = canonical(across * -4.0f), us[] = {left, left, right, right}, vs[] = {bottom, top, top, bottom};
            const float alpha = corner.m_color[3];
            const Vector3& at = each->m_at;
            for (const BoxSide& side : kBox) {
                corner.m_toward = side.normal;
                for (int i = 0; i < 4; ++i) {
                    const auto& [x, y, z] = side.corners[i];
                    corner.m_at = {canonical(at.x + float(x) * across), canonical(at.y + float(y) * up), canonical(at.z + (z > 0 ? ahead : behind))};
                    corner.m_on_texture[0] = us[i], corner.m_on_texture[1] = vs[i];
                    corner.m_color[3] = z > 0 ? alpha : 0;
                    filled.m_corners[filled.m_count++] = corner;
                }
            }
            continue;
        }
        const auto add = [&](float x, float y, float u, float v) {
            const Vector3& at = each->m_at;
            corner.m_at = m_turned ? Vector3{canonical(at.x + way.right.x * x + way.up.x * y), canonical(at.y + way.right.y * x + way.up.y * y),
                                             canonical(at.z + way.right.z * x + way.up.z * y)}
                                   : Vector3{canonical(at.x + x), canonical(at.y + y), canonical(at.z + 0.0f)};
            corner.m_on_texture[0] = u, corner.m_on_texture[1] = v;
            filled.m_corners[filled.m_count++] = corner;
        };
        add(-across, -up, left, bottom), add(-across, up, left, top), add(across, up, right, top), add(across, -up, right, bottom);
    }
    if (filled.m_count == 0) return;
    const uint32_t bytes = m_room * 4 * sizeof(BillboardCorner);
    if (!filled.m_vertices) filled.m_vertices = make_vertices(bytes, filled.m_corners.data(), kInterleaved);
    if (!filled.m_indices) filled.m_indices = make_indices(uint32_t(indices().size() * 2), indices().data(), 0);
    m_mesh.m_vertices = filled.m_vertices, m_mesh.m_parts[0].m_indices = filled.m_indices;
    m_mesh.find_first_use();
    m_node.m10 = 1;
    constexpr uint32_t kFloats = 3;
    const auto set = [&](VertexUse use, uint32_t offset, uint32_t count) {
        set_attribute(filled.m_vertices, use, offset, count << 16 | kFloats, filled.m_corners.data(), bytes);
    };
    set(kPlace, 0, 3), set(kNormal, 0xC, 3), set(kTexture0, 0x18, 2), set(kColor, 0x20, 4);
    settle_vertices(filled.m_vertices);
    set_indices(filled.m_indices, filled.m_count / 4 * 6, 1 << 16 | 2, indices().data());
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
