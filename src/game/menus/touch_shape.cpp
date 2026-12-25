#include "game/menus/touch_shape.h"

#include "game/menus/menu_calls.h"
#include "game/menus/menu_manager.h"

#include <bit>
#include <cfloat>
#include <cmath>

namespace msr::game {

namespace {

constexpr float kNear = 0.001f;                                          // at 0x006BE588
constexpr float kMargin = 0.1f;                                          // at 0x006BE574
constexpr float kFar = 100000.0f;                                        // at 0x006BE578
constexpr float kAlong = kFar * std::bit_cast<float>(0x36ED4402u);       // at 0x006BE57C: 1 by kFar by the root of 2

struct Side {
    Vector2 from, to;
};

float dot(const Vector2& a, const Vector2& b) { return a.x * b.x + a.y * b.y; }
Vector2 between(const Vector2& from, const Vector2& to) { return {to.x - from.x, to.y - from.y}; }
float squared(const Vector2& v) { return dot(v, v); }
// The original compares the bits as whole numbers.
bool is_over(float value, float limit) { return std::bit_cast<int32_t>(value) > std::bit_cast<int32_t>(limit); }

bool is_near(const Vector2& a, const Vector2& b) {   // @ 0x00522ED0
    return a.x - kNear <= b.x && a.x + kNear >= b.x && a.y - kNear <= b.y && a.y + kNear >= b.y;
}

Vector2 to_length_1(const Vector2& v) {              // @ 0x00522F34
    const float length = std::sqrt(v.x * v.x + v.y * v.y);
    if (length == 0) return v;
    const float by = 1.0f / length;
    return {v.x * by, v.y * by};
}

// At a right angle to a side, of length 1.
Vector2 facing(const Side& side) {                   // @ 0x0020FBF0
    const Vector2 along = between(side.from, side.to);
    const float length = squared(along);
    if (!is_over(length, std::bit_cast<float>(0x34000000))) return {0, 0};
    const float by = 1.0f / std::sqrt(length);
    return {-(along.y * by), along.x * by};
}

// How far along the slanting line a direction goes.
float slant(const Vector2& v) { return v.x * kAlong + v.y * kAlong; }

// Whether a point of a side's line lies between its ends, or as good as on one. in 0x00213098
bool is_on(const Side& side, const Vector2& point) {
    const Vector2 along = between(side.from, side.to);
    const float part = dot(along, between(side.from, point)) / squared(along);
    if (part >= 0 && part <= 1) return true;
    const Vector2 there{side.from.x + along.x * part, side.from.y + along.y * part};
    return is_near(side.from, there) || is_near(side.to, there);
}

// Where two sides cross. in 0x00211164
bool cross(const Side& line, const Side& side, Vector2* where) {
    const Vector2 along = between(line.from, line.to), a = between(line.from, side.from), b = between(line.from, side.to);
    const float across = a.x - b.x, down = b.y - a.y;
    const float slope = along.y * across - down * -along.x;
    const float at = a.x * down + across * a.y;
    if (slope == 0) return false;
    const Vector2 meet{-(-along.x * at) / slope, along.y * at / slope};
    if (!is_on({{0, 0}, along}, meet) || !is_on({a, b}, meet)) return false;
    *where = {meet.x + line.from.x, meet.y + line.from.y};
    return true;
}

bool crossings_are_odd(const List<Vector3>& points, const Vector2& p) {
    const uint32_t count = points.size();
    if (count < 3) return false;
    bool odd = false;
    const Vector3* before = points.end() - 1;
    for (const Vector3& now : points) {
        if ((now.y <= p.y && before->y > p.y) || (before->y <= p.y && now.y > p.y))
            if ((before->x - now.x) * (p.y - now.y) / (before->y - now.y) > p.x - now.x) odd = !odd;
        before = &now;
    }
    return odd;
}

}  // namespace

void TouchShape::measure() const {
    m_least_x = m_least_y = FLT_MAX;
    m_most_x = m_most_y = -FLT_MAX;
    for (const Vector3& p : m_points) {
        m_least_x = m_least_x < p.x ? m_least_x : p.x;
        m_least_y = m_least_y < p.y ? m_least_y : p.y;
        m_most_x = m_most_x > p.x ? m_most_x : p.x;
        m_most_y = m_most_y > p.y ? m_most_y : p.y;
    }
    m_box_out_of_date = false;
}

bool TouchShape::holds(const Vector2& p, bool by_crossings) const {
    if (!m_is_closed) return false;
    if (m_box_out_of_date) measure();
    if (p.x > m_most_x + kMargin || p.x < m_least_x - kMargin || p.y > m_most_y + kMargin || m_least_y - kMargin > p.y) return false;
    if (by_crossings) return crossings_are_odd(m_points, p);

    const Side line{p, {p.x + kFar, p.y + kFar}};
    // The nearest side that the line meets, how far that is, squared, and where. counts: false when the line only touches a
    // corner of it that it leaves the shape by.
    Side nearest{{0, 0}, {0, 0}};
    float distance = -1.0f;
    Vector2 met{0, 0};
    bool counts = true;
    for (uint32_t i = m_points.size(); i > 0; --i) {
        const Vector3& a = m_points.begin()[i - 1];
        const Vector3& b = m_points.begin()[i == m_points.size() ? 0 : i];
        const Side side{{a.x, a.y}, {b.x, b.y}};
        if (is_near(p, side.from) || is_near(p, side.to)) return true;
        Vector2 at{0, 0};
        if (!cross(line, side, &at)) continue;
        const bool enters = !((is_near(at, side.from) || is_near(at, side.to)) && slant(facing(side)) > 0);
        const float now = squared(between(p, at));
        if (distance < 0) {
            counts = enters;
        } else if (now >= distance - kMargin && distance + kMargin >= now) {
            // Two sides as near as each other, which meet at the corner there: the one that leans more to the line's side.
            const bool follows = is_near(side.from, nearest.to);
            const Vector2 one = to_length_1(follows ? between(side.from, side.to) : between(side.to, side.from));
            const Vector2 other = to_length_1(follows ? between(nearest.to, nearest.from) : between(nearest.from, nearest.to));
            if (!(slant(one) < slant(other))) continue;
            if (!counts && (enters || is_over(squared(between(met, at)), kMargin))) counts = enters;
        } else {
            if (!(now < distance)) continue;
            if (!counts && is_over(squared(between(met, at)), kMargin)) counts = enters;
        }
        nearest = side;
        distance = now;
        met = at;
    }
    if (!counts || !(distance >= 0)) return false;
    return slant(facing(nearest)) < 0;
}

void TouchShapes::add(const StringId& name, std::unique_ptr<TouchShape> shape) {
    shape->measure();
    shapes_.emplace_back(name, std::move(shape));
}

TouchShape* TouchShapes::find(uint32_t name) const {
    for (auto at = shapes_.rbegin(); at != shapes_.rend(); ++at)
        if (at->first.hash() == name) return at->second.get();
    return nullptr;
}

const TouchShape* touch_shape(uint32_t name) { return touch_shapes().find(name); }
bool holds_point(const TouchShape& shape, const Vector2& point) { return shape.holds(point); }

TouchShapes& touch_shapes() { return g_menus->m_shapes; }

}  // namespace msr::game
