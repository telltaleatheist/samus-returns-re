#include "game/collision/way_tests.h"

#include <cmath>
#include <cstdio>
#include <iterator>
#include <utility>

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

// The way of the box's middle.
Line middle_way(const Bounds2& box, const Vector2& way) {
    const Vector2 from = times(plus(box.least, box.most), 0.5f), to = plus(from, way);   // 0x00213B5C
    return {from, to, minus(to, from)};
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

Bounds2 box_of(const Shape& shape) {
    const auto& box = static_cast<const BoxShape&>(shape);
    return {box.m_least, box.m_most};
}

// Each pair's sums. The first is moved `by`, so that both are where the second's own numbers have it. asker_first: whether it's the first that goes the way.
using Sums = bool (*)(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact);

bool box_box(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool, Contact& contact) {   // @ 0x005DC124
    return box_meets_box_on_way(moved_by(box_of(first), by), way, box_of(second), contact);
}
bool box_segment(const Shape& first, const Shape& second, const Vector2& by, const Vector2& way, bool asker_first, Contact& contact) {   // @ 0x005DC688
    const Bounds2 box = moved_by(box_of(first), by);
    const auto& segment = static_cast<const SegmentShape&>(second);
    return asker_first ? box_meets_segment_on_way(box, way, segment.m_from, segment.m_to, contact)
                       : segment_meets_box_on_way(segment.m_from, segment.m_to, way, box, contact);
}

// It is always the box that goes the way here, even if the polygons ask. @ 0x005DCDD0, 0x005DDB68, 0x005424AC
uint32_t box_polygons(const Bounds2& box, const PolygonsShape& shape, const Vector2& way, const EdgeTeller& teller) {
    uint32_t answer = 0;
    visit_edges(shape, around(moved_by(box, way), box), [&](uint32_t number, uint32_t corner) {
        const Polygon& polygon = shape.m_polygons.begin()[number];
        const Edge edge = edge_of(polygon, corner);
        Contact contact;
        if (box_meets_segment_on_way(box, way, edge.from, edge.to, contact) && goes_in(polygon, corner, contact))
            answer |= teller.tell(polygon, number << 16 | corner, contact);
        return (answer & kEnough) == 0;
    });
    return answer;
}

constexpr uint32_t both(ShapeKind a, ShapeKind b) { return static_cast<uint32_t>(a) + static_cast<uint32_t>(b); }

struct NotPorted {
    uint32_t kinds;                                  // the two added up
    const char* name;
};
constexpr NotPorted kNotPorted[] = {
    {both(ShapeKind::kSegment, ShapeKind::kCircle), "a line and a circle"},              // 0x005DC8FC
    {both(ShapeKind::kCircle, ShapeKind::kCircle), "two circles"},                       // 0x005DC7E4
    {both(ShapeKind::kBox, ShapeKind::kCircle), "a box and a circle"},                   // 0x005DC3B8
    {both(ShapeKind::kCapsule, ShapeKind::kCircle), "a capsule and a circle"},           // 0x005DCB88
    {both(ShapeKind::kCapsule, ShapeKind::kBox), "a capsule and a box"},                 // 0x005DCA40
    {both(ShapeKind::kPolygons, ShapeKind::kCircle), "polygons and a circle"},           // 0x005DCCD0
    {both(ShapeKind::kPolygons, ShapeKind::kCapsule), "polygons and a capsule"},         // 0x005DCEE8
    {both(ShapeKind::kTurnedBox, ShapeKind::kSegment), "a turned box and a line"},       // 0x005DC4FC
    {both(ShapeKind::kTurnedBox, ShapeKind::kCircle), "a turned box and a circle"},      // 0x005DC250
};

// Tells the log of each pair once.
void say_not_ported(const NotPorted& pair) {
    static bool said[std::size(kNotPorted)];
    if (!std::exchange(said[&pair - kNotPorted], true)) std::fprintf(stderr, "Taken for not touching on the way, as the test isn't ported: %s\n", pair.name);
}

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

uint32_t test_way(const Shape& a, const Matrix& a_place, const Shape& b, const Matrix& b_place, const Vector2& way, ShapeListener* listener) {
    const uint32_t kinds = both(a.kind(), b.kind());
    for (const NotPorted& pair : kNotPorted)
        if (pair.kinds == kinds) return say_not_ported(pair), 0;
    const bool with_polygons = kinds == both(ShapeKind::kBox, ShapeKind::kPolygons);
    if (!with_polygons && kinds != both(ShapeKind::kBox, ShapeKind::kBox) && kinds != both(ShapeKind::kBox, ShapeKind::kSegment)) return 0;

    const bool asker_first = a.kind() == ShapeKind::kBox;
    const Shape &first = asker_first ? a : b, &second = asker_first ? b : a;
    const Matrix &its_place = asker_first ? a_place : b_place, &other_place = asker_first ? b_place : a_place;
    const Vector3 at{other_place.rows[0][3], other_place.rows[1][3], canonical((its_place.rows[2][3] + other_place.rows[2][3]) * 0.5f)};
    const Vector2 by = minus({its_place.rows[0][3], its_place.rows[1][3]}, xy(at));   // 0x0020A780
    if (with_polygons) return box_polygons(moved_by(box_of(first), by), static_cast<const PolygonsShape&>(second), way, {listener, at});

    const Sums sums = second.kind() == ShapeKind::kBox ? box_box : box_segment;
    Contact contact;
    if (!sums(first, second, by, way, asker_first, contact)) return 0;
    if (!listener) return kTouched | kEnough;
    contact.m_at = {canonical(contact.m_at.x + at.x), canonical(contact.m_at.y + at.y), canonical(contact.m_at.z + at.z)};   // 0x002177F8
    return listener->touched(ShapeListener::kNoEdge, contact);
}

}  // namespace msr::game
