#include "game/collision/polygon_tests.h"

#include <cmath>

#include "game/collision/edges.h"
#include "game/collision/shape_tests.h"

namespace msr::game {
using namespace plane;
namespace {

using crt::ge_or_nan, crt::gt_or_nan, crt::lt_or_nan;

constexpr float kNear = 0x1.0624dep-10f;             // 0.001

bool near(const Vector2& a, const Vector2& b) { return plane::near(a.x, b.x, kNear) && plane::near(a.y, b.y, kNear); }

float z_between(const Matrix& a, const Matrix& b) { return canonical((a.rows[2][3] + b.rows[2][3]) * 0.5f); }
Vector2 apart(const Matrix& a, const Matrix& b) { return minus({a.rows[0][3], a.rows[1][3]}, {b.rows[0][3], b.rows[1][3]}); }   // @ 0x0020A780

// Whether a place on the endless line through both is between them, or nearly at one of them. @ 0x00213098
bool is_between(const Vector2& from, const Vector2& to, const Vector2& at) {
    const Vector2 d = minus(to, from);
    const float share = dot(d, minus(at, from)) / dot(d, d);
    if (!lt_or_nan(share, -0.0f) && !gt_or_nan(share, 1.0f)) return true;
    const Vector2 there = plus(from, times(d, share));
    return near(from, there) || near(to, there);
}

// Tells of what `find(edge, contacts)` finds at each edge; if nothing, whether the polygons are solid and hold the other's middle.
// All that is given of the other is where it is from the polygons.
template <class Find> uint32_t meet(const PolygonsShape& polygons, const Matrix& place, const Matrix& other_place, const Bounds2& box, const Vector2& middle,
                                    ShapeListener* listener, uint32_t flags, Find&& find) {
    const Vector3 at{place.rows[0][3], place.rows[1][3], z_between(place, other_place)};
    const EdgeTeller teller{listener, at, (flags & kOtherSide) != 0};
    uint32_t answer = 0;
    visit_edges(polygons, box, [&](uint32_t number, uint32_t corner) {   // 0x0020B144, 0x0020AB58, 0x0020A88C; without a tree 0x002118B4, 0x002114DC, 0x00211310
        const Polygon& polygon = polygons.m_polygons.begin()[number];
        Contacts contacts;
        find(edge_of(polygon, corner), contacts);
        for (uint32_t i = 0; i < contacts.m_count && !(answer & kEnough); ++i) answer |= teller.tell(polygon, number << 16 | corner, contacts.m_all[i]);
        return (answer & kEnough) == 0;
    });
    if ((flags & kOutlinesOnly) || !polygons.m_solid || (answer & (kTouched | kEnough)) || !polygons_hold(polygons, middle)) return answer;
    if (!listener) return kTouched | kEnough;                             // 0x0020A79C
    Contact inside;
    inside.m_at = {canonical(middle.x + at.x), canonical(middle.y + at.y), canonical(0.0f + at.z)};
    inside.m_says = Contact::kAt | Contact::kNormal | Contact::kToward;   // though both are 0
    return listener->touched(ShapeListener::kNoEdge, inside);
}

Bounds2 bounds_of(const Polygon& polygon) {
    if (!polygon.m_bounds_are_old) return polygon.m_bounds;
    Bounds2 bounds;
    for (const Polygon::Corner& corner : polygon.m_corners) bounds = around(bounds, corner.at);
    return bounds;
}
bool is_far(const Polygon& polygon, const Vector2& point) {
    const Bounds2 bounds = bounds_of(polygon);
    return point.x > bounds.most.x + 0.1f || point.x < bounds.least.x - 0.1f || point.y > bounds.most.y + 0.1f || point.y < bounds.least.y - 0.1f;
}

// Whether a point is inside, by how many edges are to its right.
bool holds(const Polygon& polygon, const Vector2& point) {
    const Polygon::Corner* const corners = polygon.m_corners.begin();
    const uint32_t count = polygon.m_corners.size();
    if (count < 3 || is_far(polygon, point)) return false;
    bool inside = false;
    for (uint32_t i = 0, last = count - 1; i < count; last = i++) {
        const Vector2 &a = corners[i].at, &b = corners[last].at;
        if (!(a.y <= point.y && b.y > point.y) && !(b.y <= point.y && a.y > point.y)) continue;
        if ((b.x - a.x) * (point.y - a.y) / (b.y - a.y) > point.x - a.x) inside = !inside;
    }
    return inside;
}

}  // namespace

bool segments_cross(const Vector2& a, const Vector2& a_to, const Vector2& b, const Vector2& b_to, Contact& contact) {
    const Vector2 d = minus(a_to, a), from = minus(b, a), to = minus(b_to, a);
    const float x = from.x - to.x, y = to.y - from.y, under = d.y * x + y * d.x, over = from.x * y + x * from.y;
    if (under == 0.0f) return false;
    const Vector2 at{canonical(d.x * over / under), canonical(d.y * over / under)};
    if (!is_between({0, 0}, d, at) || !is_between(from, to, at)) return false;
    contact.m_at = flat(plus(at, a));
    contact.m_toward = flat(left_of(d));
    contact.m_normal = flat(left_of(minus(to, from)));
    contact.m_says |= Contact::kAt | Contact::kToward | Contact::kNormal;
    return true;
}

namespace {

constexpr float kFar = 100000.0f, kSlope = kFar * 0x1.da8804p-18f;        // the direction of the long line, over its length
float along(const Vector2& v) { return v.x * kSlope + v.y * kSlope; }

// A long line goes from the point up and to the right. The nearest edge that it crosses says by its side whether the point is inside.
struct Crossed {
    bool look(const Polygon& polygon, const Vector2& point);              // true: the point is on a corner
    bool holds() const { return !lt_or_nan(distance, 0.0f) && !ge_or_nan(along(left_of(minus(nearest.to, nearest.from))), 0.0f); }

    Edge nearest{{0, 0}, {0, 0}};
    float distance = -1.0f;                                               // to where that one is crossed, squared
};

bool Crossed::look(const Polygon& polygon, const Vector2& point) {
    const auto unit = [](const Vector2& v) {
        const float length = std::sqrt(dot(v, v));
        return length == 0.0f ? v : times(v, canonical(1.0f / length));
    };
    const auto squared = [](const Vector2& v) { return canonical(dot(v, v)); };
    if (!polygon.m_closed || polygon.m_corners.size() == 0 || is_far(polygon, point)) return false;
    const Vector2 end = plus(point, {kFar, kFar});
    const Crossed before = *this;
    bool counts = true;                                                   // not if all that was crossed is an end of an edge that the line leaves by
    Vector2 last{0, 0};
    for (uint32_t j = edges_of(polygon); j-- != 0;) {
        const Edge edge = edge_of(polygon, j);
        if (near(point, edge.from) || near(point, edge.to)) return true;
        Contact contact;
        if (!segments_cross(point, end, edge.from, edge.to, contact)) continue;
        const Vector2 at = xy(contact.m_at);
        const bool clear = !((near(at, edge.from) || near(at, edge.to)) && 0.0f < along(left_of(minus(edge.to, edge.from))));
        const float its = squared(minus(at, point));
        if (!ge_or_nan(distance, 0.0f)) {
            counts = clear;
        } else if (lt_or_nan(its, distance - 0.1f) || lt_or_nan(distance + 0.1f, its)) {
            if (ge_or_nan(its, distance)) continue;
            if (!counts && whole(squared(minus(at, last))) > 0x3DCCCCCD) counts = clear;   // 0.1
        } else {                                                          // as near as the last: two edges at one corner
            const bool follows = near(edge.from, nearest.to);
            const Vector2 out = unit(follows ? minus(edge.to, edge.from) : minus(edge.from, edge.to));
            const Vector2 back = unit(follows ? minus(nearest.from, nearest.to) : minus(nearest.to, nearest.from));
            if (ge_or_nan(along(out), along(back))) continue;
            counts |= clear;
        }
        nearest = edge, distance = its, last = at;
    }
    if (!counts) *this = before;
    return false;
}

}  // namespace

bool polygons_hold(const PolygonsShape& polygons, const Vector2& point) {
    Crossed all;
    for (uint32_t i = polygons.m_polygons.size(); i-- != 0;)
        if (all.look(polygons.m_polygons.begin()[i], point)) return true;
    return all.holds();
}

bool one_polygon_holds(const PolygonsShape& polygons, const Vector2& point) {
    for (const Polygon& polygon : polygons.m_polygons)
        if (Crossed its; its.look(polygon, point) || its.holds()) return true;
    return false;
}

uint32_t polygons_meet_segment(const PolygonsShape& polygons, const Matrix& place, const Shape& other, const Matrix& its_place, ShapeListener* listener, uint32_t flags) {
    const auto& segment = static_cast<const SegmentShape&>(other);
    const Vector2 by = apart(place, its_place), from = minus(segment.m_from, by), to = minus(segment.m_to, by);
    return meet(polygons, place, its_place, around(Line{from, to}), times(plus(from, to), 0.5f), listener, flags, [&](const Edge& edge, Contacts& contacts) {
        // The original has the edge first with a tree, and the line first without.
        Contact& contact = contacts.m_all[0];
        contacts.m_count = polygons.m_has_nodes ? segments_cross(edge.from, edge.to, from, to, contact) : segments_cross(from, to, edge.from, edge.to, contact);
    });
}

uint32_t polygons_meet_circle(const PolygonsShape& polygons, const Matrix& place, const Shape& other, const Matrix& its_place, ShapeListener* listener, uint32_t flags) {
    const auto& circle = static_cast<const CircleShape&>(other);
    const Vector2 middle = minus(circle.m_middle, apart(place, its_place));
    const float half = canonical(circle.m_radius * 2.0f * 0.5f);
    return meet(polygons, place, its_place, {minus(middle, {half, half}), plus(middle, {half, half})}, middle, listener, flags, [&](const Edge& edge, Contacts& contacts) {
        segment_meets_circle(edge.from, edge.to, middle, circle.m_radius, !(flags & kOutlinesOnly), contacts);
    });
}

uint32_t polygons_meet_box(const PolygonsShape& polygons, const Matrix& place, const Shape& other, const Matrix& its_place, ShapeListener* listener, uint32_t flags) {
    const auto& shape = static_cast<const BoxShape&>(other);
    const Vector2 by = apart(place, its_place);
    const Bounds2 box{minus(shape.m_least, by), minus(shape.m_most, by)};
    return meet(polygons, place, its_place, box, times(plus(box.least, box.most), 0.5f), listener, flags, [&](const Edge& edge, Contacts& contacts) {   // 0x00210634
        box_meets_segment(box, edge.from, edge.to, !(flags & kOutlinesOnly), contacts);
        for (uint32_t i = 0; i < contacts.m_count; ++i) std::swap(contacts.m_all[i].m_toward, contacts.m_all[i].m_normal);
    });
}

uint32_t polygons_meet_capsule(const PolygonsShape& polygons, const Matrix& place, const Shape& other, const Matrix& its_place, ShapeListener* listener, uint32_t flags) {
    const auto& shape = static_cast<const CapsuleShape&>(other);
    const Capsule capsule{minus(shape.m_middle, apart(place, its_place)), shape.m_half_length, shape.m_radius};
    return meet(polygons, place, its_place, box_around(capsule), capsule.middle, listener, flags, [&](const Edge& edge, Contacts& contacts) {   // 0x0020AE5C, 0x002116D4
        // With a tree the original never tells of an edge that is wholly inside, and without one it has the edge second.
        segment_meets_capsule(edge.from, edge.to, capsule, !polygons.m_has_nodes && !(flags & kOutlinesOnly), contacts);
        if (polygons.m_has_nodes) return;
        for (uint32_t i = 0; i < contacts.m_count; ++i) std::swap(contacts.m_all[i].m_toward, contacts.m_all[i].m_normal);                  // 0x0021752C
    });
}

// Edge by edge, without a tree. The original puts the contacts where a is, though the sums are done where b is: they are only right with both in one place.
uint32_t polygons_meet_polygons(const PolygonsShape& a, const Matrix& a_place, const Shape& other, const Matrix& b_place, ShapeListener* listener, uint32_t flags) {
    const auto& b = static_cast<const PolygonsShape&>(other);
    const Vector2 by = apart(a_place, b_place);
    const EdgeTeller teller{listener, {a_place.rows[0][3], a_place.rows[1][3], z_between(a_place, b_place)}, (flags & kOtherSide) != 0};
    const bool inside = !(flags & kOutlinesOnly);
    uint32_t answer = 0;
    for (uint32_t i = 0; i < a.m_polygons.size() && !(answer & kEnough); ++i) {   // 0x00208FB8
        const Polygon& first = a.m_polygons.begin()[i];
        for (uint32_t j = 0; j < b.m_polygons.size() && !(answer & kEnough); ++j) {
            const Polygon& second = b.m_polygons.begin()[j];
            for (uint32_t k = 0; k < edges_of(first) && !(answer & kEnough); ++k) {
                const Edge its = edge_of(first, k), edge{plus(its.from, by), plus(its.to, by)};
                for (uint32_t m = 0; m < edges_of(second) && !(answer & kEnough); ++m) {
                    const Edge against = edge_of(second, m);
                    Contact contact;
                    if (segments_cross(edge.from, edge.to, against.from, against.to, contact)) answer |= teller.tell(first, i << 16 | k, contact);
                }
            }
            if (!inside || first.m_corners.size() == 0 || second.m_corners.size() == 0) continue;
            // Whether the first corner of one is inside the other, even if edges cross and enough is known.
            const auto tell_inside = [&](const Polygon& outer, const Vector2& at, const Polygon& inner, uint32_t number) {
                if (!outer.m_closed || !holds(outer, at)) return;
                Contact contact;
                contact.m_at = {at.x, at.y, inner.m18};
                contact.m_says = Contact::kAt;
                answer |= teller.tell(outer, number << 16, contact);
            };
            tell_inside(first, minus(second.m_corners.begin()[0].at, by), second, i);
            tell_inside(second, plus(first.m_corners.begin()[0].at, by), first, j);
        }
    }
    return answer;
}

}  // namespace msr::game
