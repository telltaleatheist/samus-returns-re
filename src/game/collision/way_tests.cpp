#include "game/collision/way_tests.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "crt/float_math.h"
#include "game/collision/edges.h"
#include "game/collision/line_tests.h"

namespace msr::game {
using namespace plane;
namespace {

using crt::gt_or_nan, crt::le_or_nan, crt::lt_or_nan;

constexpr float kNearNormal = 0x1.4f8b58p-17f;       // at 0x0053A5A0, 0.00001
constexpr float kNearLevel = 0x1.0624dep-10f;        // at 0x0053A5AC and 0x0053B544, 0.001

Bounds2 moved_by(const Bounds2& box, const Vector2& by) { return {plus(box.least, by), plus(box.most, by)}; }
Vector2 size_of(const Bounds2& box) { return minus(box.most, box.least); }

float nearest(float at, float least, float most) { return at <= least ? least : lt_or_nan(at, most) ? at : most; }

Line line_along(const Vector2& from, const Vector2& way) {
    const Vector2 to = plus(from, way);
    return {from, to, minus(to, from)};
}
// The way of the box's middle.
Line middle_way(const Bounds2& box, const Vector2& way) { return line_along(times(plus(box.least, box.most), 0.5f), way); }   // 0x00213B5C

Vector3 opposite(const Vector3& v) { return {-v.x, -v.y, -v.z}; }

// A way of a circle's middle into a box that is larger by the circle: the side or the round corner that it meets. The corners go around from the least.
struct Rounded {
    bool at_corner;
    uint32_t number;                                 // of the corner, or of the side after it
    Vector2 corner;
};
bool line_meets_rounded_box(const Line& line, const Bounds2& box, float radius, Contact& contact, Rounded& met) {
    const Vector2 corners[] = {box.least, {box.least.x, box.most.y}, box.most, {box.most.x, box.least.y}};
    const Vector2 out[] = {{-radius, 0}, {0, radius}, {radius, 0}, {0, -radius}};
    for (uint32_t i = 0; i < 4; ++i)
        if (line_meets_segment(line, plus(corners[i], out[i]), plus(corners[(i + 1) % 4], out[i]), contact)) return met = {false, i, corners[i]}, true;
    constexpr float kPi = 0x1.921fb6p1f, kHalf = 0x1.921fb6p0f;
    struct Quarter { uint32_t corner; float from, to; };
    for (const Quarter& q : {Quarter{0, -kPi, -kHalf}, Quarter{3, -kHalf, 0}, Quarter{2, 0, kHalf}, Quarter{1, kHalf, kPi}}) {
        if (!line_meets_circle(line, corners[q.corner], radius, contact)) continue;      // 0x00538A98
        const float angle = crt::f32_atan2(contact.m_normal.y, contact.m_normal.x);
        if (!lt_or_nan(angle, q.from) && angle <= q.to) return met = {true, q.corner, corners[q.corner]}, true;
    }
    return false;
}

// Whether it is a capsule's straight side that met.
bool is_sideways(const Vector3& v) {                 // 0x005CCB7C, by 0.001 from 0x006C85A0
    const auto is = [&v](float x) { return near(v.x, x, kNearLevel) && near(v.y, 0, kNearLevel) && near(v.z, 0, kNearLevel); };
    return is(1) || is(-1);
}

// Where the middle of a box of that size is while the box touches the edge: a box again, or six corners. @ 0x0053B314
struct Outline {
    uint32_t count;
    Vector2 corners[6];
};
Outline outline_around(const Vector2& size, const Vector2& from, const Vector2& to) {
    const Vector2 half = times(size, 0.5f), d = minus(to, from);
    const auto beside = [&](const Vector2& at, float x, float y) { return Vector2{canonical(at.x + x * half.x), canonical(at.y + y * half.y)}; };
    if (near(d.x, 0, kNearLevel) || near(d.y, 0, kNearLevel)) {
        const Bounds2 box = around(around(Bounds2{}, from), to);
        return {4, {beside({box.least.x, box.most.y}, -1, 1), beside(box.most, 1, 1), beside({box.most.x, box.least.y}, 1, -1), beside(box.least, -1, -1)}};
    }
    const Vector2 left = from.x < to.x ? from : to, right = from.x > to.x ? from : to;
    if (right.y > left.y)
        return {6, {beside(left, -1, 1), beside(right, -1, 1), beside(right, 1, 1), beside(right, 1, -1), beside(left, 1, -1), beside(left, -1, -1)}};
    return {6, {beside(left, -1, 1), beside(left, 1, 1), beside(right, 1, 1), beside(right, 1, -1), beside(right, -1, -1), beside(left, -1, -1)}};
}

// The outline's side that the line goes into first. @ 0x00538E6C
bool line_meets_outline(const Line& line, const Outline& outline, Contact& contact) {
    bool meets = false;
    for (uint32_t i = 0; i < outline.count; ++i) {
        Contact side;
        if (!line_meets_segment(line, outline.corners[i], outline.corners[(i + 1) % outline.count], side)) continue;
        if (side.m_share < (meets ? contact.m_share : 0x1.fffffep127f)) contact = side, meets = true;
    }
    return meets;
}

// Where a moved box, by now there, touches the edge.
Vector2 touched_at(const Bounds2& box, const Vector2& from, const Vector2& to, const Vector2& size, const Contact& of_middle) {
    const Vector3 &normal = of_middle.m_normal, &middle = of_middle.m_at;
    if (near(to.x - from.x, 0, kNearLevel)) return {from.x, nearest(middle.y, lesser(from.y, to.y), greater(from.y, to.y))};
    if (near(to.y - from.y, 0, kNearLevel)) return {nearest(middle.x, lesser(from.x, to.x), greater(from.x, to.x)), from.y};
    // One of the box's sides stops at an end of the edge
    const auto beside = [&](const Vector2& end) { return Vector2{end.x, nearest(end.y, box.least.y, box.most.y)}; };
    const auto level_with = [&](const Vector2& end) { return Vector2{nearest(end.x, box.least.x, box.most.x), end.y}; };
    if (near(normal.x, 1, kNearNormal)) return beside(to.x <= from.x ? from : to);
    if (near(normal.x, -1, kNearNormal)) return beside(from.x <= to.x ? from : to);
    if (near(normal.y, 1, kNearNormal)) return level_with(to.y <= from.y ? from : to);
    if (near(normal.y, -1, kNearNormal)) return level_with(from.y <= to.y ? from : to);
    // One of its corners stops on the edge
    const Vector2 half = times(size, 0.5f);
    return {canonical(normal.x > 0.0f ? middle.x - half.x : middle.x + half.x), canonical(normal.y > 0.0f ? middle.y - half.y : middle.y + half.y)};
}

// The shapes as they are, or moved by so much: by nothing isn't the same, as it makes 0 of -0.
Bounds2 box_of(const Shape& shape) {
    const auto& box = static_cast<const BoxShape&>(shape);
    return {box.m_least, box.m_most};
}
Bounds2 box_of(const Shape& shape, const Vector2& by) { return moved_by(box_of(shape), by); }
Circle circle_of(const Shape& shape) {
    const auto& circle = static_cast<const CircleShape&>(shape);
    return {circle.m_middle, circle.m_radius};
}
Circle circle_of(const Shape& shape, const Vector2& by) {
    const Circle circle = circle_of(shape);
    return {plus(circle.middle, by), circle.radius};
}
Capsule capsule_of(const Shape& shape, const Vector2& by) {
    const auto& capsule = static_cast<const CapsuleShape&>(shape);
    return {plus(capsule.m_middle, by), capsule.m_half_length, capsule.m_radius};
}

// Each pair's sums. The first is moved `by`, so that both are where the second's own numbers have it. asker_first: whether it's the first that goes the way.
using Sums = bool (*)(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact);

bool box_box(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool, Contact& contact) {   // @ 0x005DC124
    return box_meets_box_on_way(box_of(first, by), way, box_of(second), contact);
}
bool box_segment(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact) {   // @ 0x005DC688
    const Bounds2 box = box_of(first, by);
    const auto& segment = static_cast<const SegmentShape&>(second);
    return asker_first ? box_meets_segment_on_way(box, way, segment.m_from, segment.m_to, contact)
                       : segment_meets_box_on_way(segment.m_from, segment.m_to, way, box, contact);
}
bool circle_segment(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact) {   // @ 0x005DC8FC
    const Circle circle = circle_of(first, by);
    const auto& segment = static_cast<const SegmentShape&>(second);
    return asker_first ? circle_meets_segment_on_way(circle, way, segment.m_from, segment.m_to, contact)
                       : segment_meets_circle_on_way(segment.m_from, segment.m_to, way, circle, contact);
}
bool circle_circle(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool, Contact& contact) {   // @ 0x005DC7E4
    return circle_meets_circle_on_way(circle_of(first, by), way, circle_of(second), contact);
}
bool circle_box(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact) {   // @ 0x005DC3B8
    const Circle circle = circle_of(first, by);
    const Bounds2 box = box_of(second);
    return asker_first ? circle_meets_box_on_way(circle, way, box, contact) : box_meets_circle_on_way(box, way, circle, contact);
}
bool capsule_box(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact) {   // @ 0x005DCA40
    const Capsule capsule = capsule_of(first, by);
    const Bounds2 box = box_of(second);
    return asker_first ? capsule_meets_box_on_way(capsule, way, box, contact) : box_meets_capsule_on_way(box, way, capsule, contact);
}
bool capsule_circle(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact) {   // @ 0x005DCB88
    const Capsule capsule = capsule_of(first, by);
    const Circle circle = circle_of(second);
    return asker_first ? capsule_meets_circle_on_way(capsule, way, circle, contact) : circle_meets_capsule_on_way(circle, way, capsule, contact);
}

// It is never the polygons that go the way, even if they ask. `meets` are the sums with an edge, and `reach` is the box around it on its whole way.
template <class Meets>
uint32_t with_polygons(const Bounds2& reach, const PolygonsShape& shape, const EdgeTeller& teller, Meets&& meets) {
    uint32_t answer = 0;
    visit_edges(shape, reach, [&](uint32_t number, uint32_t corner) {
        const Polygon& polygon = shape.m_polygons.begin()[number];
        const Edge edge = edge_of(polygon, corner);
        Contact contact;
        if (meets(edge.from, edge.to, contact) && goes_in(polygon, corner, contact)) answer |= teller.tell(polygon, number << 16 | corner, contact);
        return (answer & kEnough) == 0;
    });
    return answer;
}
uint32_t test_with_polygons(const Shape& first, const Vector2& by, const PolygonsShape& polygons, const Vector2& way, const EdgeTeller& teller) {
    if (first.kind() == ShapeKind::kBox) {           // @ 0x005DCDD0, 0x005DDB68, 0x005424AC
        const Bounds2 box = box_of(first, by);
        return with_polygons(around(moved_by(box, way), box), polygons, teller, [&](auto& from, auto& to, Contact& c) { return box_meets_segment_on_way(box, way, from, to, c); });
    }
    if (first.kind() == ShapeKind::kCircle) {        // @ 0x005DCCD0, 0x005DD844, 0x00542138
        const Circle circle = circle_of(first, by);
        const Bounds2 reach = around(box_around(circle), box_around(Circle{plus(circle.middle, way), circle.radius}));
        return with_polygons(reach, polygons, teller, [&](auto& from, auto& to, Contact& c) { return circle_meets_segment_on_way(circle, way, from, to, c); });
    }
    const Capsule capsule = capsule_of(first, by);   // @ 0x005DCEE8, 0x005DDE3C, 0x00542CC4
    const Bounds2 reach = around(box_around(capsule), box_around(Capsule{plus(capsule.middle, way), capsule.half_length, capsule.radius}));
    return with_polygons(reach, polygons, teller, [&](auto& from, auto& to, Contact& c) { return capsule_meets_segment_on_way(capsule, way, from, to, c); });
}

constexpr uint32_t both(ShapeKind a, ShapeKind b) { return static_cast<uint32_t>(a) + static_cast<uint32_t>(b); }

// A turned box in its own axes, where it is upright. A circle meets it on its way, but in the original not the other way round; with a line both ways.
bool turned_box_on_way(const TurnedBoxShape& box, const Matrix& place, const Shape& other, const Vector2& by, const Vector2& way, bool box_goes, Contact& contact) {
    const float angle = box.angle_at(place);
    const TurnedBox turned = turned_box(plus(box.m_middle, by), angle, box.m_size);
    const BoxAxes axes(turned, angle);
    const Vector2 its_way = axes.put_in(way);
    if (other.kind() == ShapeKind::kCircle) {        // @ 0x005DC250, 0x005391D0, 0x00538BF0
        if (box_goes) return false;
        const auto& circle = static_cast<const CircleShape&>(other);
        const Vector2 halfway = axes.put_in(minus(times(plus(times(circle.m_middle, 2.0f), way), 0.5f), turned.middle));
        if (!circle_meets_box_on_way({minus(halfway, times(its_way, 0.5f)), circle.m_radius}, its_way, axes.upright(), contact)) return false;
    } else {                                         // @ 0x005DC4FC, 0x00539FCC, 0x0053A110, 0x00538AEC
        const auto& segment = static_cast<const SegmentShape&>(other);
        const Vector2 middle = axes.put_in(minus(times(plus(segment.m_to, segment.m_from), 0.5f), turned.middle));
        const Vector2 half = times(axes.put_in(minus(segment.m_to, segment.m_from)), 0.5f), from = minus(middle, half), to = plus(middle, half);
        if (!(box_goes ? box_meets_segment_on_way(axes.upright(), its_way, from, to, contact) : segment_meets_box_on_way(from, to, its_way, axes.upright(), contact))) return false;
    }
    axes.put_out(contact);
    return true;
}

// The one of the two that comes first in its pair's sums.
int rank(ShapeKind kind) { return kind == ShapeKind::kTurnedBox ? 4 : kind == ShapeKind::kCapsule ? 3 : kind == ShapeKind::kCircle ? 2 : kind == ShapeKind::kBox ? 1 : 0; }

struct Pair {
    uint32_t kinds;
    Sums sums;                                       // null: with polygons, or a turned box
};
constexpr Pair kPairs[] = {
    {both(ShapeKind::kBox, ShapeKind::kBox), box_box}, {both(ShapeKind::kBox, ShapeKind::kSegment), box_segment},
    {both(ShapeKind::kCircle, ShapeKind::kSegment), circle_segment}, {both(ShapeKind::kCircle, ShapeKind::kCircle), circle_circle},
    {both(ShapeKind::kCircle, ShapeKind::kBox), circle_box}, {both(ShapeKind::kCapsule, ShapeKind::kBox), capsule_box},
    {both(ShapeKind::kCapsule, ShapeKind::kCircle), capsule_circle}, {both(ShapeKind::kBox, ShapeKind::kPolygons), nullptr},
    {both(ShapeKind::kCircle, ShapeKind::kPolygons), nullptr}, {both(ShapeKind::kCapsule, ShapeKind::kPolygons), nullptr},
    {both(ShapeKind::kTurnedBox, ShapeKind::kSegment), nullptr}, {both(ShapeKind::kTurnedBox, ShapeKind::kCircle), nullptr},
};

}  // namespace

bool box_meets_box_on_way(const Bounds2& box, const Vector2& way, const Bounds2& still, Contact& contact) {
    const Vector2 half = times(size_of(box), 0.5f);
    if (!line_meets_box(middle_way(box, way), {minus(still.least, half), plus(still.most, half)}, contact)) return false;
    // From where the middle is, always on to the right or up, whichever side it is that meets
    Vector2 at = xy(contact.m_at);
    if (le_or_nan(std::abs(contact.m_normal.x), 0.0f)) at = {at.x + canonical(way.x / way.y) * half.y, at.y + half.y};
    else at = {at.x + half.x, at.y + canonical(way.y / way.x) * half.x};
    contact.m_at = {lesser(greater(at.x, still.least.x), still.most.x), lesser(greater(at.y, still.least.y), still.most.y), 0};
    contact.m_toward = {-contact.m_normal.x, -contact.m_normal.y, -contact.m_normal.z};
    return true;
}

bool box_meets_segment_on_way(const Bounds2& box, const Vector2& way, const Vector2& from, const Vector2& to, Contact& contact) {
    const Vector2 left = left_of(minus(to, from));
    if (near(dot(way, left), 0, kNearNormal)) return false;               // along the edge
    const Vector2 size = size_of(box);
    Contact of_middle;
    if (!line_meets_outline(middle_way(box, way), outline_around(size, from, to), of_middle)) return false;
    if (!(dot(xy(of_middle.m_normal), left) > 0.0f)) return false;        // from behind
    const Vector3 normal = of_middle.m_normal;
    contact.m_share = of_middle.m_share;
    contact.m_at = flat(touched_at(moved_by(box, times(way, contact.m_share)), from, to, size, of_middle));
    contact.m_normal = normal;
    contact.m_toward = {-normal.x, -normal.y, -normal.z};
    contact.m_says |= Contact::kShare | Contact::kAt | Contact::kToward | Contact::kNormal;
    return true;
}

bool segment_meets_box_on_way(const Vector2& from, const Vector2& to, const Vector2& way, const Bounds2& still, Contact& contact) {
    if (!box_meets_segment_on_way(still, {-way.x, -way.y}, from, to, contact)) return false;
    contact.m_at = flat(plus(xy(contact.m_at), times(way, contact.m_share)));
    std::swap(contact.m_toward, contact.m_normal);
    return true;
}

bool circle_meets_segment_on_way(const Circle& circle, const Vector2& way, const Vector2& from, const Vector2& to, Contact& contact) {
    const Vector2 d = minus(to, from);
    const float by = canonical(1.0f / std::sqrt(dot(d, d)));
    const Vector2 left{-canonical(d.y * by), canonical(d.x * by)};
    if (dot(way, left) > 0.0f || dot(minus(circle.middle, from), left) <= 0.0f) return false;      // from behind, or begun there
    const Line line = line_along(circle.middle, way);
    const Vector2 out = times(left, circle.radius);
    Contact of_middle;
    if (!line_meets_segment(line, plus(from, out), plus(to, out), of_middle)) {
        if (!line_meets_capsule(line, from, to, circle.radius, of_middle) || whole(of_middle.m_share) > 0x3F7FFFFE) return false;      // an end of it
        if (gt_or_nan(0.0f, dot(xy(of_middle.m_normal), left))) return false;
    }
    contact.m_share = of_middle.m_share;
    contact.m_normal = flat(left);                   // the edge's, at its ends too
    contact.m_toward = opposite(of_middle.m_normal);
    contact.m_at = flat(minus(plus(circle.middle, times(way, of_middle.m_share)), times(xy(of_middle.m_normal), circle.radius)));
    contact.m_says |= Contact::kShare | Contact::kAt | Contact::kToward | Contact::kNormal;
    return true;
}

bool segment_meets_circle_on_way(const Vector2& from, const Vector2& to, const Vector2& way, const Circle& still, Contact& contact) {
    if (!circle_meets_segment_on_way(still, {-way.x, -way.y}, from, to, contact)) return false;
    contact.m_at = flat(plus(xy(contact.m_at), times(way, contact.m_share)));
    std::swap(contact.m_toward, contact.m_normal);
    return true;
}

bool circle_meets_circle_on_way(const Circle& circle, const Vector2& way, const Circle& still, Contact& contact) {
    if (!line_meets_circle(line_along(circle.middle, way), still.middle, canonical(circle.radius + still.radius), contact)) return false;
    Vector2 toward = minus(still.middle, xy(contact.m_at));
    if (const float length = std::sqrt(dot(toward, toward)); length != 0.0f) toward = times(toward, canonical(1.0f / length));   // 0x00522F34
    contact.m_at = flat(plus(xy(contact.m_at), times(toward, circle.radius)));
    return true;
}

bool circle_meets_box_on_way(const Circle& circle, const Vector2& way, const Bounds2& still, Contact& contact) {
    Rounded met;
    if (!line_meets_rounded_box(line_along(circle.middle, way), still, circle.radius, contact, met)) return false;
    if (!met.at_corner) {
        const float r = circle.radius;
        const Vector2 in[] = {{r, 0}, {0, -r}, {-r, 0}, {0, r}};
        contact.m_at = flat(plus(xy(contact.m_at), in[met.number]));
        contact.m_toward = opposite(contact.m_normal);
        return true;
    }
    contact.m_at = flat(met.corner);                 // the normal becomes that of a side; m_toward stays
    const auto sign = [](float x) { return x > 0.0f ? 1.0f : x < 0.0f ? -1.0f : 0.0f; };
    const Vector3 normal = contact.m_normal;
    contact.m_normal = le_or_nan(std::abs(normal.x), std::abs(normal.y)) ? Vector3{0, sign(normal.y), normal.z} : Vector3{sign(normal.x), 0, normal.z};
    return true;
}

// The circle goes the other way.
bool box_meets_circle_on_way(const Bounds2& box, const Vector2& way, const Circle& still, Contact& contact) {
    Rounded met;
    const Vector2 middle = still.middle, there = minus(middle, way);
    if (!line_meets_rounded_box({middle, there, minus(there, middle)}, box, still.radius, contact, met)) return false;
    const float r = still.radius;
    const Vector2 in[] = {{r, 0}, {0, -r}, {-r, 0}, {0, r}};
    contact.m_at = flat(met.at_corner ? plus(met.corner, minus(middle, xy(contact.m_at))) : plus(middle, in[met.number]));
    contact.m_toward = contact.m_normal;
    contact.m_normal = opposite(contact.m_normal);
    return true;
}

bool capsule_meets_segment_on_way(const Capsule& capsule, const Vector2& way, const Vector2& from, const Vector2& to, Contact& contact) {
    if (box_meets_segment_on_way(middle_of(capsule), way, from, to, contact) && near(std::abs(contact.m_toward.x), 1, kNearNormal)) return true;
    if (circle_meets_segment_on_way(top_of(capsule), way, from, to, contact) && contact.m_toward.y >= 0.0f) return true;
    return circle_meets_segment_on_way(bottom_of(capsule), way, from, to, contact) && contact.m_toward.y <= 0.0f;
}

bool capsule_meets_box_on_way(const Capsule& capsule, const Vector2& way, const Bounds2& still, Contact& contact) {
    if (circle_meets_box_on_way(top_of(capsule), way, still, contact) && contact.m_toward.y >= 0.0f) return true;
    if (circle_meets_box_on_way(bottom_of(capsule), way, still, contact) && contact.m_toward.y <= 0.0f) return true;
    Contact of_box;
    if (!box_meets_box_on_way(middle_of(capsule), way, still, of_box) || !is_sideways(of_box.m_toward)) return false;
    contact = of_box;
    return true;
}

bool box_meets_capsule_on_way(const Bounds2& box, const Vector2& way, const Capsule& still, Contact& contact) {
    const bool meets_end = (box_meets_circle_on_way(box, way, top_of(still), contact) && contact.m_normal.y >= 0.0f) ||
                           (box_meets_circle_on_way(box, way, bottom_of(still), contact) && contact.m_normal.y <= 0.0f);
    Contact of_box;
    if (!box_meets_box_on_way(box, way, middle_of(still), of_box)) return meets_end;
    if (!meets_end || is_sideways(of_box.m_toward)) contact = of_box;
    return true;
}

// The box between its ends counts with its straight sides only, not with a corner.
bool capsule_meets_circle_on_way(const Capsule& capsule, const Vector2& way, const Circle& still, Contact& contact) {
    if (circle_meets_circle_on_way(top_of(capsule), way, still, contact) && contact.m_toward.y >= 0.0f) return true;
    if (circle_meets_circle_on_way(bottom_of(capsule), way, still, contact) && contact.m_toward.y <= 0.0f) return true;
    return box_meets_circle_on_way(middle_of(capsule), way, still, contact) && contact.m_toward.y == 0.0f;
}

bool circle_meets_capsule_on_way(const Circle& circle, const Vector2& way, const Capsule& still, Contact& contact) {
    if (circle_meets_circle_on_way(circle, way, top_of(still), contact) && contact.m_normal.y >= 0.0f) return true;
    if (circle_meets_circle_on_way(circle, way, bottom_of(still), contact) && contact.m_normal.y <= 0.0f) return true;
    return circle_meets_box_on_way(circle, way, middle_of(still), contact);
}

uint32_t test_way(const Shape& a, const Matrix& a_place, const Shape& b, const Matrix& b_place, const Vector2& way, ShapeListener* listener) {
    const uint32_t kinds = both(a.kind(), b.kind());
    const Pair* const pair = std::ranges::find(kPairs, kinds, &Pair::kinds);
    if (pair == std::end(kPairs)) return 0;

    const bool asker_first = rank(a.kind()) >= rank(b.kind());
    const Shape &first = asker_first ? a : b, &second = asker_first ? b : a;
    const Matrix &its_place = asker_first ? a_place : b_place, &other_place = asker_first ? b_place : a_place;
    const Vector3 at{other_place.rows[0][3], other_place.rows[1][3], canonical((its_place.rows[2][3] + other_place.rows[2][3]) * 0.5f)};
    const Vector2 by = minus({its_place.rows[0][3], its_place.rows[1][3]}, xy(at));   // 0x0020A780
    const bool is_turned = first.kind() == ShapeKind::kTurnedBox;
    if (!pair->sums && !is_turned) return test_with_polygons(first, by, static_cast<const PolygonsShape&>(second), way, {listener, at});

    Contact contact;
    if (!(is_turned ? turned_box_on_way(static_cast<const TurnedBoxShape&>(first), its_place, second, by, way, asker_first, contact) : pair->sums(first, second, by, way, asker_first, contact))) return 0;
    if (!listener) return kTouched | kEnough;
    contact.m_at = {canonical(contact.m_at.x + at.x), canonical(contact.m_at.y + at.y), canonical(contact.m_at.z + at.z)};   // 0x002177F8
    return listener->touched(ShapeListener::kNoEdge, contact);
}

}  // namespace msr::game
