#include "game/menus/placement.h"

#include <cfloat>
#include <initializer_list>

#include "crt/arm_float.h"
#include "game/math/interpolate.h"

namespace msr::game {

using crt::canonical;

namespace {

// Places are parts of the stage in both directions, so a turn goes through units that are alike. The original has the lower
// screen's shape here, 240 by 320, for the upper screen too: docs/menus.md, "Place".
constexpr float kHeightOverWidth = 0.75f, kWidthOverHeight = 0x1.555556p+0f;

float origin_in(Edge edge, float at, float parent_size, float smallest, float largest) {
    switch (edge) {
        case Edge::kMiddle: return canonical(at * 2.0f + parent_size * 0.5f - (largest + smallest) * 0.5f);
        case Edge::kNear: return canonical(at * 2.0f - smallest);
        case Edge::kFar: return canonical(parent_size - largest);
        default: return at;
    }
}

float place_of_edge(Edge edge, float at, float size) {
    switch (edge) {
        case Edge::kMiddle: return canonical(at + size * 0.5f);
        case Edge::kFar: return canonical(at + size);
        default: return at;
    }
}

}  // namespace

Vector2 Look::outside(const Vector2& offset) const {
    Vector2 v{canonical(offset.x * m_scale.x), canonical(offset.y * m_scale.y)};
    if (m_angle != 0.0f) {
        v.y = canonical(v.y * kHeightOverWidth);
        v = turned(v, m_angle);
        v.y = canonical(v.y * kWidthOverHeight);
    }
    return v;
}

Vector2 Look::place_of(const Vector2& offset) const {
    const Vector2 v = outside(offset);
    return {canonical(v.x + m_position.x), canonical(v.y + m_position.y)};
}

void Look::box(Vector2& smallest, Vector2& largest) const {
    if (m_angle == 0.0f) {
        smallest = place_of({0, 0});
        largest = {canonical(smallest.x + m_size.x * m_scale.x), canonical(smallest.y + m_size.y * m_scale.y)};
        return;
    }
    smallest = {FLT_MAX, FLT_MAX};
    largest = {-FLT_MAX, -FLT_MAX};
    // the corners. @ 0x0020A490
    for (const Vector2& corner : {Vector2{0, 0}, Vector2{m_size.x, 0}, m_size, Vector2{0, m_size.y}}) {
        const Vector2 at = place_of(corner);
        if (at.x > largest.x) largest.x = at.x;
        if (crt::le_or_nan(at.x, smallest.x)) smallest.x = at.x;
        if (at.y > largest.y) largest.y = at.y;
        if (crt::le_or_nan(at.y, smallest.y)) smallest.y = at.y;
    }
}

Vector2 Look::origin_in(const Vector2& parent_size) const {
    if (m_across == Edge::kOrigin && m_down == Edge::kOrigin) return m_position;
    Vector2 smallest, largest;
    box(smallest, largest);
    return {game::origin_in(m_across, m_position.x, parent_size.x, smallest.x, largest.x),
            game::origin_in(m_down, m_position.y, parent_size.y, smallest.y, largest.y)};
}

Vector2 Look::place_of_edge(Edge across, Edge down) const {
    const Vector2 origin = origin_in({1, 1});
    return {game::place_of_edge(across, origin.x, canonical(m_size.x * m_scale.x)),
            game::place_of_edge(down, origin.y, canonical(m_size.y * m_scale.y))};
}

Color between(const Color& a, const Color& b, float t) {
    const auto part = [t](float x, float y) { return x < 0.0f ? y : y < 0.0f ? x : interpolate(x, y, t); };
    return {part(a.r, b.r), part(a.g, b.g), part(a.b, b.b), part(a.a, b.a)};
}

void combine(const Placement& parent, Placement& result, const Placement& own, uint32_t parent_changes, uint32_t changes) {
    result.m_in_tree = parent.m_in_tree;
    result.m_enabled = parent.m_enabled && own.m_enabled;
    result.m_visible = parent.m_visible && own.m_visible;
    result.m_stage = own.m_stage == Placement::kParentsStage ? parent.m_stage : own.m_stage;
    result.m_angle = canonical(own.m_angle + parent.m_angle);
    result.m_depth = canonical(own.m_depth + parent.m_depth);
    result.m_color = {canonical(own.m_color.r * parent.m_color.r), canonical(own.m_color.g * parent.m_color.g),   // 0x001E48C8
                      canonical(own.m_color.b * parent.m_color.b), canonical(own.m_color.a * parent.m_color.a)};
    result.m_size = own.m_size;
    result.m_scale = {canonical(own.m_scale.x * parent.m_scale.x), canonical(own.m_scale.y * parent.m_scale.y)};
    if (!(changes & kPlaceChanged)) return;
    result.m_across = result.m_down = Edge::kOrigin;
    Vector2 at = own.origin_in(parent.m_size);
    if (parent_changes & (kAngleChanged | kScaleChanged)) at = parent.outside(at);
    result.m_position = {canonical(at.x + parent.m_position.x), canonical(at.y + parent.m_position.y)};
}

}  // namespace msr::game
