#include "game/collision/line_tests.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"

namespace msr::game {
namespace {

using crt::canonical, crt::ge_or_nan, crt::gt_or_nan, crt::le_or_nan, crt::lt_or_nan;

// The original compares some floats as whole numbers: a NaN is then the greatest, and what is below zero less than any above.
int32_t whole(float x) { return std::bit_cast<int32_t>(canonical(x)); }
int32_t whole_less(float x) { return std::bit_cast<int32_t>(-canonical(x)); }   // of -x
constexpr int32_t kOne = 0x3F800000;

Vector2 minus(const Vector2& a, const Vector2& b) { return {canonical(a.x - b.x), canonical(a.y - b.y)}; }
Vector2 plus(const Vector2& a, const Vector2& b) { return {canonical(a.x + b.x), canonical(a.y + b.y)}; }
Vector2 times(const Vector2& a, float by) { return {canonical(a.x * by), canonical(a.y * by)}; }
float dot(const Vector2& a, const Vector2& b) { return a.x * b.x + a.y * b.y; }
Vector3 flat(const Vector2& v) { return {v.x, v.y, 0}; }
Vector2 xy(const Vector3& v) { return {v.x, v.y}; }

Vector2 over_length(const Vector2& v) {
    const float length = std::sqrt(dot(v, v));
    return length == 0.0f ? v : Vector2{canonical(v.x / length), canonical(v.y / length)};
}
bool near(float a, float b, float by) { return a - by <= b && a + by >= b; }

struct Edge {
    Vector2 from, to;
};

uint32_t edges_of(const Polygon& polygon) {
    const uint32_t corners = polygon.m_corners.size();
    return !polygon.m_closed && corners != 0 ? corners - 1 : corners;
}
Edge edge_of(const Polygon& polygon, uint32_t corner) {   // 0x0020FC58
    const Polygon::Corner* const corners = polygon.m_corners.begin();
    return {corners[corner].at, corners[polygon.m_corners.size() - 1 == corner ? 0 : corner + 1].at};
}

// The edge that a line in that direction comes to next, from this one. @ 0x0021F1E0
Edge edge_beside(const Polygon& polygon, uint32_t corner, const Vector2& toward) {
    const Edge edge = edge_of(polygon, corner);
    const uint32_t count = edges_of(polygon);
    if (dot(minus(edge.to, edge.from), toward) > 0.0f) return edge_of(polygon, count - 1 == corner ? 0 : corner + 1);
    return edge_of(polygon, corner == 0 ? count - 1 : corner - 1);
}

// Whether a line that meets an edge right at its end goes in there, and doesn't only brush the corner. @ 0x0021F31C
bool goes_in(const Polygon& polygon, uint32_t corner, const Contact& contact) {
    const Edge edge = edge_of(polygon, corner);
    const Vector2 along = minus(edge.to, edge.from);
    const float squared = dot(along, along);
    const int32_t share = whole(dot(along, minus(xy(contact.m_at), edge.from)) / squared);              // 0x0021F19C
    if (static_cast<uint32_t>(share) - 0x3727C5ACu <= 0x085839ACu) return true;                         // from 0.00001 to 0.99999
    Vector2 normal{0, 0};                                                                               // 0x0020FBF0
    if (whole(squared) > 0x34000000) {
        const float by = canonical(1.0f / std::sqrt(squared));
        normal = {-canonical(along.y * by), canonical(along.x * by)};
    }
    const Vector2 back{-contact.m_toward.x, -contact.m_toward.y};
    const bool at_its_end = share > 0x3F7FFF58;
    const Vector2 out = at_its_end ? along : minus(edge.from, edge.to);
    const Edge next = edge_beside(polygon, corner, out);
    const Vector2 other = at_its_end ? minus(next.to, next.from) : minus(next.from, next.to);
    const float side = dot(normal, other) < 0.0f ? -1.0f : 1.0f;
    const auto longer = [](const Vector2& v) { return std::abs(v.y) > std::abs(v.x) ? std::abs(v.y) : std::abs(v.x); };
    if (gt_or_nan(longer(other) * -0.1f, dot(other, back) * side)) return false;
    return !lt_or_nan(longer(out) * 0.1f, dot(out, back) * side);
}

// @ 0x0021C31C, 0x0021E93C
uint32_t test_polygons(const Line& line, const PolygonsShape& shape, ShapeListener& listener) {
    uint32_t answer = 0;
    const auto test_edge = [&](uint32_t number, uint32_t corner) {
        const Polygon& polygon = shape.m_polygons.begin()[number];
        const Edge edge = edge_of(polygon, corner);
        Contact contact;
        if (line_meets_segment(line, edge.from, edge.to, contact) && goes_in(polygon, corner, contact)) answer |= listener.touched(number << 16 | corner, contact);
    };
    if (!shape.m_has_nodes) {
        for (uint32_t i = 0; i < shape.m_polygons.size(); ++i)
            for (uint32_t j = 0; j < edges_of(shape.m_polygons.begin()[i]); ++j) {
                if (answer & kEnough) return answer;
                test_edge(i, j);
            }
        return answer;
    }
    visit(shape.m_nodes, around(line), [&](uint32_t thing) {
        const uint32_t number = thing >> 16, corner = thing & 0xFFFF;
        // FIX (A): the original looks for an edge that isn't there outside the lists
        if (number < shape.m_polygons.size() && corner < shape.m_polygons.begin()[number].m_corners.size() && edges_of(shape.m_polygons.begin()[number]) != 0) test_edge(number, corner);
        return (answer & kEnough) == 0;
    });
    return answer;
}

// Puts a contact with one of the polygons where the shape is. vtable 0x006E7710
class PlacedPolygons : public ShapeListener {
 public:
    PlacedPolygons(const PolygonsShape& shape, const Matrix& place, ShapeListener* listener) : shape_(shape), place_(place), listener_(listener) {}
    uint32_t touched(uint32_t edge, const Contact& contact) override {   // @ 0x00545740
        if (!listener_) return kTouched;
        Contact placed = contact;
        placed.m_at = {canonical(contact.m_at.x + place_.rows[0][3] + 0.0f), canonical(contact.m_at.y + place_.rows[1][3] + 0.0f),
                       canonical(contact.m_at.z + place_.rows[2][3] + shape_.m_polygons.begin()[edge >> 16].m18 * 0.5f)};
        placed.m_says |= Contact::kAt | Contact::kEdge;
        return listener_->touched(edge, placed);
    }

 private:
    const PolygonsShape& shape_;
    const Matrix& place_;
    ShapeListener* const listener_;
};

// Against a box that is turned: as an upright one about 0, 0, with the line put into its own axes. @ 0x0021B898, 0x0021E1B8, 0x0021EBA0
bool meets_turned_box(const Line& line, const TurnedBoxShape& box, const Vector2& middle, float angle, Contact& contact) {
    const float cosine = crt::f32_cos(angle), sine = crt::f32_sin(angle);
    const Vector2 across{cosine, sine}, up{-sine, cosine};
    const auto put_in = [&](const Vector2& v) { return Vector2{canonical(dot(v, across)), canonical(dot(v, up))}; };
    const Vector2 center = put_in(minus(times(plus(line.to, line.from), 0.5f), middle)), half = times(put_in(minus(line.to, line.from)), 0.5f);
    Line inside{minus(center, half), plus(center, half)};
    inside.along = minus(inside.to, inside.from);
    const Vector2 size = times(box.m_size, 0.5f);
    if (!line_meets_box(inside, {{-size.x, -size.y}, size}, contact)) return false;
    const float back = -canonical(angle), back_cosine = crt::f32_cos(back), back_sine = crt::f32_sin(back);
    const auto put_out = [&](const Vector3& v) {
        return Vector2{canonical(v.x * back_cosine + v.y * back_sine), canonical(v.x * -back_sine + v.y * back_cosine)};
    };
    contact.m_at = flat(plus(put_out(contact.m_at), middle));
    contact.m_toward = flat(put_out(contact.m_toward));
    contact.m_normal = flat(put_out(contact.m_normal));
    return true;
}

}  // namespace

Bounds2 around(const Line& line) {
    return {{lesser(line.from.x, line.to.x), lesser(line.from.y, line.to.y)}, {greater(line.from.x, line.to.x), greater(line.from.y, line.to.y)}};
}

bool line_meets_segment(const Line& line, const Vector2& a, const Vector2& b, Contact& contact) {
    const Vector2 d = line.along, across{canonical(a.y - b.y), -canonical(a.x - b.x)};
    const float against = dot(d, across);
    if (whole_less(against) <= 0x37480000) return false;                  // 0.0000119, so nothing for a line of no length
    const float speed = -canonical(against);
    const Vector2 off = minus(line.from, b);
    const float before = off.x * across.x + off.y * across.y;
    if (gt_or_nan(0.0f, before)) return false;
    const float squared = dot(d, d);
    if (gt_or_nan(before * before, squared * speed * speed)) return false;
    const float beside = d.y * off.x - d.x * off.y, more = speed * 0x1.9p-17f;
    if (gt_or_nan(-more, beside) || gt_or_nan(beside, more + speed)) return false;
    const float share = canonical(before / speed);
    if (whole(share) > kOne) return false;
    const float length = std::sqrt(squared);
    contact.m_share = share;
    contact.m_at = flat(plus(line.from, times(d, share)));
    contact.m_toward = {canonical(d.x / length), canonical(d.y / length), 0};
    contact.m_normal = flat(over_length(across));
    contact.m_says |= Contact::kShare | Contact::kAt | Contact::kToward | Contact::kNormal;
    return true;
}

bool line_meets_circle(const Line& line, const Vector2& middle, float radius, Contact& contact) {
    const Vector2 d = line.along, off = minus(line.from, middle);
    const float squared = dot(d, d), twice = dot(off, d) * 2.0f;
    if (whole(std::abs(squared)) <= 0x2D51B717) return false;             // 1.19e-11
    const float under = twice * twice - squared * 4.0f * (dot(off, off) - radius * radius);
    if (0.0f > under) return false;
    float share;
    if (under == 0.0f) {
        share = -twice / (squared * 2.0f);
    } else {
        const float root = std::sqrt(under), last = (root - twice) / (squared * 2.0f), first = (-twice - root) / (squared * 2.0f);
        share = le_or_nan(last, first) ? last : first;
    }
    share = canonical(share);
    if (gt_or_nan(0.0f, share) || whole(share) > kOne) return false;
    const Vector2 at = plus(line.from, times(d, share)), in = minus(middle, at);
    if (ge_or_nan(0.0f, dot(in, d))) return false;
    const Vector2 toward = over_length(in);
    contact.m_at = flat(at);
    contact.m_toward = flat(toward);
    contact.m_normal = {-toward.x, -toward.y, 0};
    contact.m_share = share;
    contact.m_says |= Contact::kShare | Contact::kAt | Contact::kToward | Contact::kNormal;
    return true;
}

bool line_meets_box(const Line& line, const Bounds2& box, Contact& contact) {
    const Vector2 d = line.along;
    float enter = 0.0f, leave = 0x1.fffffep127f;
    const auto within = [&](float from, float along, float least, float most) {
        if (whole(std::abs(along)) < 0x34000000) return !(from < least) && !(from > most);
        const float by = 1.0f / along;
        float first = (least - from) * by, last = (most - from) * by;
        if (last < first) std::swap(first, last);
        if (le_or_nan(enter, first)) enter = canonical(first);
        leave = leave < last ? leave : last;
        return !(enter > leave);
    };
    if (!within(line.from.x, d.x, box.least.x, box.most.x) || !within(line.from.y, d.y, box.least.y, box.most.y)) return false;
    if (gt_or_nan(0.0f, enter) || whole(enter) > kOne) return false;
    const Vector2 at = plus(line.from, times(d, enter));
    if (enter == 0.0f) {                                                  // it starts inside, or on the box
        if (at.x != box.least.x && at.x != box.most.x && at.y != box.least.y && at.y != box.most.y) return false;
        if (near(at.x, line.from.x, 0x1.4f8b58p-17f) && near(at.y, line.from.y, 0x1.4f8b58p-17f)) return false;
    }
    Vector3 normal{-1, 0, 0};                                             // of the nearest side. 0x0021E7DC
    float nearest = std::abs(at.x - box.least.x);
    const auto nearer = [&](float distance, const Vector3& its) {
        if (std::abs(distance) < nearest) nearest = std::abs(distance), normal = its;
    };
    nearer(at.x - box.most.x, {1, 0, 0});
    nearer(at.y - box.least.y, {0, -1, 0});
    nearer(at.y - box.most.y, {0, 1, 0});
    if (gt_or_nan(normal.x * d.x + normal.y * d.y, 0.0f)) return false;
    contact.m_share = enter;
    contact.m_at = flat(at);
    contact.m_toward = flat(over_length(d));
    contact.m_normal = normal;
    contact.m_says |= Contact::kShare | Contact::kAt | Contact::kToward | Contact::kNormal;
    return true;
}

bool line_meets_capsule(const Line& line, const Vector2& low, const Vector2& high, float radius, Contact& contact) {
    const Vector2 d = line.along, up = minus(high, low);
    const float up_squared = dot(up, up);
    Vector2 nearest = low;                                                // to where the line starts. 0x0021E874
    if (whole(up_squared) >= 0x28800000) {
        float share = dot(up, minus(line.from, low)) / up_squared;
        share = share <= 0.0f ? 0.0f : lt_or_nan(share, 1.0f) ? share : 1.0f;
        nearest = plus(low, times(up, share));
    }
    const Vector2 off = minus(nearest, line.from);
    if (!gt_or_nan(dot(off, off), radius * radius)) return false;         // it starts inside

    const float side = up.x * (low.y - line.from.y) - up.y * (low.x - line.from.x);
    if (!le_or_nan(side * side, up_squared * (radius * radius))) {        // it starts beside the straight part, or beyond it
        const float by = canonical(radius / std::sqrt(up_squared));
        const Vector2 out{canonical(up.y * by), -canonical(by * up.x)};
        if (ge_or_nan(side, 0.0f) ? line_meets_segment(line, plus(high, out), plus(low, out), contact)
                                  : line_meets_segment(line, minus(low, out), minus(high, out), contact))
            return true;
    }
    const float squared = canonical(dot(d, d));                           // 0x0021EB8C
    if (whole(squared) < 0x34000000) return false;
    const Vector2 to_low = minus(low, line.from), to_high = minus(high, line.from);
    const bool high_first = dot(to_high, to_high) < dot(to_low, to_low);
    for (const Vector2& end : {high_first ? high : low, high_first ? low : high}) {
        const Vector2 from_end = minus(line.from, end);
        const float outside = dot(from_end, from_end) - radius * radius;
        if (outside < 0.0f) return false;
        const float closing = from_end.x * d.x + from_end.y * d.y, under = closing * closing - squared * outside;
        if (lt_or_nan(under, 0.0f)) continue;
        const float way = -(closing + std::sqrt(under));
        if (lt_or_nan(way, 0.0f) || gt_or_nan(way, squared)) continue;
        contact.m_share = canonical(way / squared);
        contact.m_at = flat(plus(line.from, times(d, contact.m_share)));
        Vector2 normal = plus(from_end, times(d, contact.m_share));
        const float length = std::sqrt(dot(normal, normal));
        if (length != 0.0f) normal = times(normal, 1.0f / length);
        contact.m_normal = flat(normal);
        const bool no_length = near(line.from.x, line.to.x, 0x1.0624dep-10f) && near(line.from.y, line.to.y, 0x1.0624dep-10f);   // 0x0021EAF0
        contact.m_toward = no_length ? Vector3{0, 0, 0} : flat(times(d, 1.0f / std::sqrt(dot(d, d))));
        contact.m_says |= Contact::kShare | Contact::kAt | Contact::kToward | Contact::kNormal;
        return true;
    }
    return false;
}

uint32_t test_line(const Line& line, const Shape& shape, const Matrix& place, ShapeListener* listener) {
    const float z = place.rows[2][3];
    const Vector2 by{place.rows[0][3], place.rows[1][3]};
    Contact contact;
    bool meets = false;
    switch (shape.kind()) {
        case ShapeKind::kSegment: {                                       // 0x002181F0
            const auto& s = static_cast<const SegmentShape&>(shape);
            meets = line_meets_segment(line, plus(s.m_from, by), plus(s.m_to, by), contact);
            break;
        }
        case ShapeKind::kCircle: {                                        // 0x00217FF4
            const auto& s = static_cast<const CircleShape&>(shape);
            meets = line_meets_circle(line, plus(s.m_middle, by), s.m_radius, contact);
            break;
        }
        case ShapeKind::kBox: {                                           // 0x00217EF4
            const auto& s = static_cast<const BoxShape&>(shape);
            meets = line_meets_box(line, {plus(s.m_least, by), plus(s.m_most, by)}, contact);
            break;
        }
        case ShapeKind::kCapsule: {                                       // 0x002180DC
            const auto& s = static_cast<const CapsuleShape&>(shape);
            const Vector2 middle = plus(s.m_middle, by), half{0, s.m_half_length};
            meets = line_meets_capsule(line, minus(middle, half), plus(middle, half), s.m_radius, contact);
            break;
        }
        case ShapeKind::kTurnedBox: {                                     // 0x00217CE8
            const auto& s = static_cast<const TurnedBoxShape&>(shape);
            meets = meets_turned_box(line, s, plus(s.m_middle, by), s.angle_at(place), contact);
            break;
        }
        case ShapeKind::kPolygons: {                                      // 0x00217E1C
            const auto& s = static_cast<const PolygonsShape&>(shape);
            PlacedPolygons placed(s, place, listener);
            const Vector2 back{-by.x, -by.y};
            return test_polygons({plus(line.from, back), plus(line.to, back), line.along}, s, placed);
        }
        case ShapeKind::kCompound: break;
    }
    if (!meets) return 0;
    if (!listener) return kTouched | kEnough;
    contact.m_at = {canonical(contact.m_at.x + 0.0f), canonical(contact.m_at.y + 0.0f), canonical(contact.m_at.z + z)};   // 0x002177F8
    return listener->touched(ShapeListener::kNoEdge, contact);
}

}  // namespace msr::game
