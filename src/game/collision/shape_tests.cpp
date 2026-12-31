#include "game/collision/shape_tests.h"

#include <cmath>
#include <utility>

#include "crt/float_math.h"
#include "game/collision/plane.h"
#include "game/collision/polygon_tests.h"

namespace msr::game {
using namespace plane;
namespace {

using crt::gt_or_nan, crt::le_or_nan, crt::lt_or_nan;

constexpr float kNear = 0x1.0624dep-10f;             // at 0x006C52DC, 0.001

bool holds(const Bounds2& box, const Vector2& at) { return at.x >= box.least.x && at.x <= box.most.x && at.y >= box.least.y && at.y <= box.most.y; }
bool circle_holds(const Vector2& middle, float radius, const Vector2& at) {   // @ 0x00213948
    const Vector2 off = minus(middle, at);
    return dot(off, off) <= radius * radius;
}
Vector2 middle_of(const Vector2& a, const Vector2& b) { return times(plus(a, b), 0.5f); }   // @ 0x00213B5C

Bounds2 moved_by(const BoxShape& box, const Vector2& by) { return {plus(box.m_least, by), plus(box.m_most, by)}; }

// Each pair's sums. The one that isn't `still` is moved `by`, so that both are where the still one's own numbers have it.
using Sums = void (*)(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts);

void segment_circle(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {   // @ 0x001FD6D0
    const auto& segment = static_cast<const SegmentShape&>(first);
    const auto& circle = static_cast<const CircleShape&>(second);
    segment_meets_circle(segment.m_from, segment.m_to, plus(circle.m_middle, by), circle.m_radius, inside, contacts);
}
void circle_circle(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {    // @ 0x001FD4A0
    const auto& moved = static_cast<const CircleShape&>(first);
    const auto& still = static_cast<const CircleShape&>(second);
    circle_meets_circle(still.m_middle, still.m_radius, plus(moved.m_middle, by), moved.m_radius, inside, contacts);
}
void box_segment(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {      // @ 0x001FCF90
    const auto& segment = static_cast<const SegmentShape&>(second);
    box_meets_segment(moved_by(static_cast<const BoxShape&>(first), by), segment.m_from, segment.m_to, inside, contacts);
}
void box_circle(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {       // @ 0x001FD0C0
    const auto& circle = static_cast<const CircleShape&>(second);
    const auto& box = static_cast<const BoxShape&>(first);
    box_meets_circle({box.m_least, box.m_most}, plus(circle.m_middle, by), circle.m_radius, inside, contacts);
}
void box_box(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {          // @ 0x001FC8E4
    const auto& still = static_cast<const BoxShape&>(second);
    box_meets_box(moved_by(static_cast<const BoxShape&>(first), by), {still.m_least, still.m_most}, inside, contacts);
}
void capsule_segment(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {  // @ 0x001FD7E8
    const auto& capsule = static_cast<const CapsuleShape&>(first);
    const auto& segment = static_cast<const SegmentShape&>(second);
    segment_meets_capsule(segment.m_from, segment.m_to, {plus(capsule.m_middle, by), capsule.m_half_length, capsule.m_radius}, inside, contacts);
}
void circle_capsule(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {   // @ 0x001FD5B8
    const auto& circle = static_cast<const CircleShape&>(first);
    const auto& capsule = static_cast<const CapsuleShape&>(second);
    circle_meets_capsule({plus(circle.m_middle, by), circle.m_radius}, {capsule.m_middle, capsule.m_half_length, capsule.m_radius}, inside, contacts);
}
void box_capsule(const Shape& first, const Shape& second, const Vector2& by, bool inside, Contacts& contacts) {      // @ 0x001FCE60
    const auto& capsule = static_cast<const CapsuleShape&>(second);
    box_meets_capsule(moved_by(static_cast<const BoxShape&>(first), by), {capsule.m_middle, capsule.m_half_length, capsule.m_radius}, inside, contacts);
}

void turned_box_segment(const TurnedBox& box, const Shape& second, bool inside, Contacts& contacts) {                // @ 0x001FD33C
    const auto& segment = static_cast<const SegmentShape&>(second);
    turned_box_meets_segment(box, segment.m_from, segment.m_to, inside, contacts);
}
void turned_box_circle(const TurnedBox& box, const Shape& second, bool inside, Contacts& contacts) {                 // @ 0x001FCCFC
    const auto& circle = static_cast<const CircleShape&>(second);
    turned_box_meets_circle(box, {circle.m_middle, circle.m_radius}, inside, contacts);
}
void turned_box_box(const TurnedBox& box, const Shape& second, bool inside, Contacts& contacts) {                    // @ 0x001FCA14
    const auto& still = static_cast<const BoxShape&>(second);
    turned_box_meets_box(box, {still.m_least, still.m_most}, inside, contacts);
}
void turned_box_capsule(const TurnedBox& box, const Shape& second, bool inside, Contacts& contacts) {                // @ 0x001FD1D8
    const auto& capsule = static_cast<const CapsuleShape&>(second);
    turned_box_meets_capsule(box, {capsule.m_middle, capsule.m_half_length, capsule.m_radius}, inside, contacts);
}
void turned_box_turned_box(const TurnedBox& box, const Shape& second, bool inside, Contacts& contacts) {             // @ 0x001FCB78
    const auto& still = static_cast<const TurnedBoxShape&>(second);
    turned_box_meets_turned_box(box, {still.m_middle, still.m_across, still.m_up, still.m_size}, inside, contacts);
}
// The first of those, moved `by`, and turned as its place is.
TurnedBox turned_at(const TurnedBoxShape& box, const Matrix& place, const Vector2& by) {
    return turned_box(plus(box.m_middle, by), box.angle_at(place), box.m_size);
}
// With another turned box the original turns the first by both places, and the other, which is as its file has it, by none.
TurnedBox turned_at(const TurnedBoxShape& box, const Matrix& place, const Matrix& others, const Vector2& by) {
    return turned_box(plus(box.m_middle, by), box.angle_at(place, others), box.m_size);
}

constexpr uint32_t both(ShapeKind a, ShapeKind b) { return static_cast<uint32_t>(a) + static_cast<uint32_t>(b); }

struct Pair {
    uint32_t kinds;                                  // the two added up, which no other pair here comes to
    ShapeKind leads;                                 // the kind that has to come first
    enum { kFirst, kSecond } still;
    Sums sums;
    decltype(&polygons_meet_circle) with_polygons = nullptr;   // instead of sums, for polygons and another
    decltype(&turned_box_box) with_turned_box = nullptr;       // instead of sums, for a turned box and another that is still
};
constexpr Pair kPairs[] = {
    {both(ShapeKind::kSegment, ShapeKind::kCircle), ShapeKind::kSegment, Pair::kFirst, segment_circle},
    {both(ShapeKind::kCircle, ShapeKind::kCircle), ShapeKind::kBox, Pair::kSecond, circle_circle},   // neither is a box, so two circles always change places
    {both(ShapeKind::kBox, ShapeKind::kSegment), ShapeKind::kBox, Pair::kSecond, box_segment},
    {both(ShapeKind::kBox, ShapeKind::kCircle), ShapeKind::kBox, Pair::kFirst, box_circle},
    {both(ShapeKind::kBox, ShapeKind::kBox), ShapeKind::kBox, Pair::kSecond, box_box},
    {both(ShapeKind::kCapsule, ShapeKind::kSegment), ShapeKind::kCapsule, Pair::kSecond, capsule_segment},
    {both(ShapeKind::kCircle, ShapeKind::kCapsule), ShapeKind::kCircle, Pair::kSecond, circle_capsule},
    {both(ShapeKind::kBox, ShapeKind::kCapsule), ShapeKind::kBox, Pair::kSecond, box_capsule},
    {both(ShapeKind::kPolygons, ShapeKind::kSegment), ShapeKind::kPolygons, {}, nullptr, polygons_meet_segment},
    {both(ShapeKind::kPolygons, ShapeKind::kCircle), ShapeKind::kPolygons, {}, nullptr, polygons_meet_circle},
    {both(ShapeKind::kPolygons, ShapeKind::kBox), ShapeKind::kPolygons, {}, nullptr, polygons_meet_box},
    {both(ShapeKind::kPolygons, ShapeKind::kCapsule), ShapeKind::kPolygons, {}, nullptr, polygons_meet_capsule},
    {both(ShapeKind::kPolygons, ShapeKind::kPolygons), ShapeKind::kPolygons, {}, nullptr, polygons_meet_polygons},
    {both(ShapeKind::kTurnedBox, ShapeKind::kSegment), ShapeKind::kTurnedBox, Pair::kSecond, nullptr, nullptr, turned_box_segment},
    {both(ShapeKind::kTurnedBox, ShapeKind::kCircle), ShapeKind::kTurnedBox, Pair::kSecond, nullptr, nullptr, turned_box_circle},
    {both(ShapeKind::kTurnedBox, ShapeKind::kBox), ShapeKind::kTurnedBox, Pair::kSecond, nullptr, nullptr, turned_box_box},
    {both(ShapeKind::kTurnedBox, ShapeKind::kCapsule), ShapeKind::kTurnedBox, Pair::kSecond, nullptr, nullptr, turned_box_capsule},
    {both(ShapeKind::kTurnedBox, ShapeKind::kTurnedBox), ShapeKind::kTurnedBox, Pair::kSecond, nullptr, nullptr, turned_box_turned_box},
};

struct Side { Vector2 from, to; };
Side left_side(const Capsule& c) {                   // 0x00212EFC
    const Bounds2 box = middle_of(c);
    return {box.least, {box.least.x, box.most.y}};
}
Side right_side(const Capsule& c) {                  // 0x00212F50
    const Bounds2 box = middle_of(c);
    return {box.most, {box.most.x, box.least.y}};
}
bool capsule_holds(const Capsule& c, const Vector2& at) {   // @ 0x00212FA4
    return holds(middle_of(c), at) || circle_holds(bottom_of(c).middle, c.radius, at) || circle_holds(top_of(c).middle, c.radius, at);
}

constexpr int32_t kNearWhole = 0x3A83126F;           // 0.001
int32_t higher(const Contact& a, const Contact& b) { return whole(std::abs(canonical(a.m_at.y - b.m_at.y))); }

// Of a capsule's ends only the outer halves count. The top's: not below -0; the bottom's: not above it.
constexpr uint32_t kTopEnds = 0x80800000;
constexpr int32_t kBottomEnds = 0x00800000;
bool is_upper(const Contact& contact) { return static_cast<uint32_t>(whole(contact.m_normal.y)) < kTopEnds; }
bool is_lower(const Contact& contact) { return whole(contact.m_normal.y) < kBottomEnds; }

constexpr uint32_t kMostOfCapsule = 4;
void add_apart(const Contact& contact, Contacts& contacts) {   // @ 0x0020FDD4
    if (contacts.m_count == kMostOfCapsule) return;
    for (uint32_t i = 0; i < contacts.m_count; ++i)
        if (higher(contacts.m_all[i], contact) < kNearWhole) return;
    contacts.m_all[contacts.m_count++] = contact;
}

}  // namespace

void Contacts::add(const Vector2& at, const Vector2& toward, const Vector2& normal) {
    m_all[m_count++] = {flat(at), flat(toward), flat(normal), 0, Contact::kAt | Contact::kNormal | Contact::kToward};
}
void Contacts::add_inside(const Vector2& at) { m_all[m_count++] = {flat(at), {0, 0, 0}, {0, 0, 0}, 0, Contact::kAt}; }

void segment_meets_circle(const Vector2& from, const Vector2& to, const Vector2& middle, float radius, bool inside, Contacts& contacts) {
    if (near(from.x, to.x, kNear) && near(from.y, to.y, kNear)) return;
    const Vector2 d = minus(to, from), off = minus(from, middle);
    const float squared = dot(d, d), twice = dot(off, d) * 2.0f;
    if (whole(std::abs(squared)) <= 0x2D51B717) return;                   // 1.19e-11
    const float under = twice * twice - squared * 4.0f * (dot(off, off) - radius * radius);
    if (0.0f > under) return;
    const auto within = [](float share) { return !gt_or_nan(0.0f, share) && whole(share) <= kOne; };
    if (under == 0.0f) {                                                  // it only brushes the circle
        const float share = canonical(-twice / (squared * 2.0f));
        if (within(share)) {
            const Vector2 at = plus(from, times(d, share)), toward = over_length(minus(middle, at));
            contacts.add(at, toward, {-toward.x, -toward.y});
            return;
        }
    } else {
        const float root = std::sqrt(under);
        for (const float share : {canonical((root - twice) / (squared * 2.0f)), canonical((-twice - root) / (squared * 2.0f))}) {
            if (!within(share)) continue;
            const Vector2 at = plus(from, times(d, share));
            contacts.add(at, over_length(left_of(d)), over_length(minus(at, middle)));
        }
    }
    if (contacts.m_count == 0 && inside && circle_holds(middle, radius, from)) contacts.add_inside(middle_of(from, to));
}

void box_meets_segment(const Bounds2& box, const Vector2& from, const Vector2& to, bool inside, Contacts& contacts) {
    if (near(from.x, to.x, kNear) && near(from.y, to.y, kNear)) return;
    const Vector2 d = minus(to, from);
    // How far along the line each side is; the side beyond is its number with the last bit changed (0x002176DC).
    const float by_x = 1.0f / d.x, by_y = 1.0f / d.y;
    const float shares[4] = {canonical((box.least.x - from.x) * by_x), canonical((box.most.x - from.x) * by_x),
                             canonical((box.most.y - from.y) * by_y), canonical((box.least.y - from.y) * by_y)};
    static constexpr Vector2 kSides[4] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}};   // @ 0x00217710
    const uint32_t x = shares[0] > shares[1] ? 1 : 0, y = gt_or_nan(shares[2], shares[3]) ? 3 : 2;
    const uint32_t in = lt_or_nan(shares[x], shares[y]) ? y : x, out = gt_or_nan(shares[x ^ 1], shares[y ^ 1]) ? y ^ 1 : x ^ 1;
    const float enter = shares[in], leave = shares[out];
    if (!(leave < 0.0f) && le_or_nan(enter, leave) && whole(enter) <= kOne) {
        // One that is wholly inside comes here too and has no contact: the original doesn't notice it.
        const Vector2 normal = left_of(d);
        if (!gt_or_nan(0.0f, enter)) contacts.add(plus(from, times(d, enter)), kSides[in], normal);
        if (!gt_or_nan(0.0f, leave) && whole(leave) <= kOne) contacts.add(plus(from, times(d, leave)), kSides[out], normal);
        return;
    }
    if (inside && holds(box, from)) contacts.add_inside(middle_of(from, to));
}

void circle_meets_circle(const Vector2& a, float a_radius, const Vector2& b, float b_radius, bool inside, Contacts& contacts) {
    const Vector2 d = minus(b, a);
    const float distance = canonical(std::sqrt(dot(d, d))), sum = a_radius + b_radius;
    const auto add_within = [&](const Vector2& at) { contacts.add(at, {0, 1}, {-0.0f, -1}); };
    if (distance == 0.0f && a_radius == b_radius) return add_within(a);
    if (distance > sum) return;
    if (!le_or_nan(std::abs(a_radius - b_radius), distance)) {            // one is inside the other
        if (!inside) return;
        if (circle_holds(b, b_radius, a)) return add_within(a);
        if (circle_holds(a, a_radius, b)) add_within(b);
        return;
    }
    const Vector2 toward{canonical(d.x / distance), canonical(d.y / distance)};
    const float squared = a_radius * a_radius, along = canonical((squared - b_radius * b_radius + distance * distance) / (distance * 2.0f));
    const Vector2 between = plus(a, times(toward, along));
    if (sum == distance) return contacts.add(between, toward, {-toward.x, -toward.y});
    const float beside = canonical(std::sqrt(squared - along * along));
    const Vector2 step{canonical(toward.y * beside), -canonical(toward.x * beside)};
    for (const Vector2& at : {plus(between, step), minus(between, step)}) contacts.add(at, over_length(minus(a, at)), over_length(minus(at, b)));
}

void box_meets_circle(const Bounds2& box, const Vector2& middle, float radius, bool inside, Contacts& contacts) {
    const auto nearest = [](float at, float least, float most) { return at <= least ? least : lt_or_nan(at, most) ? at : most; };   // 0x00213B84
    const Vector2 off = minus(middle, {nearest(middle.x, box.least.x, box.most.x), nearest(middle.y, box.least.y, box.most.y)});
    if (!(radius * radius > dot(off, off))) return;
    const Vector2 corners[4] = {box.least, {box.least.x, box.most.y}, box.most, {box.most.x, box.least.y}};   // 0x00213C08
    for (uint32_t i = 0; i < 4; ++i) {
        Contacts side;
        segment_meets_circle(corners[i], corners[(i + 1) % 4], middle, radius, false, side);
        for (uint32_t j = 0; j < side.m_count; ++j) contacts.m_all[contacts.m_count++] = side.m_all[j];
    }
    if (contacts.m_count != 0 || !inside) return;
    if (holds(box, middle)) contacts.add_inside(middle);
    else if (circle_holds(middle, radius, box.least)) contacts.add_inside(middle_of(box.least, box.most));
}

void box_meets_box(const Bounds2& a, const Bounds2& b, bool inside, Contacts& contacts) {
    const Bounds2 shared{{greater(a.least.x, b.least.x), greater(a.least.y, b.least.y)}, {lesser(a.most.x, b.most.x), lesser(a.most.y, b.most.y)}};
    if (gt_or_nan(0.0f, lesser(shared.most.y - shared.least.y, shared.most.x - shared.least.x))) return;
    // Of the corners of what they share, those that are level with a side of both.
    const auto level = [](const Bounds2& box, const Vector2& at) { return at.x == box.least.x || at.x == box.most.x || at.y == box.least.y || at.y == box.most.y; };
    const auto corner = [&](const Vector2& at, float x, float y) {
        if (!level(a, at) || !level(b, at)) return;
        const bool a_is_further = x < 0 ? a.least.x < b.least.x : a.most.x > b.most.x;
        const Vector2 sideways{x, 0}, upright{0, y};
        contacts.add(at, a_is_further ? upright : sideways, a_is_further ? sideways : upright);
    };
    corner({shared.least.x, shared.most.y}, -1, 1);
    corner({shared.most.x, shared.least.y}, 1, -1);
    corner(shared.least, -1, -1);
    corner(shared.most, 1, 1);
    if (contacts.m_count != 0 || !inside) return;
    if (const Vector2 middle = middle_of(b.least, b.most); holds(a, middle)) contacts.add_inside(middle);
    else if (holds(b, a.least)) contacts.add_inside(middle_of(a.least, a.most));
}

void segment_meets_capsule(const Vector2& from, const Vector2& to, const Capsule& capsule, bool inside, Contacts& contacts) {
    const auto add = [&](const Contact& contact) {
        if (contacts.m_count == 0 || (contacts.m_count < 2 && higher(contacts.m_all[0], contact) > kNearWhole)) contacts.m_all[contacts.m_count++] = contact;
    };
    const auto with_end = [&](const Circle& end, auto&& counts) {
        Contacts found;
        segment_meets_circle(from, to, end.middle, end.radius, false, found);
        for (uint32_t i = 0; i < found.m_count; ++i)
            if (counts(found.m_all[i].m_normal.y)) add(found.m_all[i]);
    };
    with_end(bottom_of(capsule), [](float y) { return whole(y) <= 0x34000000; });                          // 0.00000012
    with_end(top_of(capsule), [](float y) { return static_cast<uint32_t>(whole(y)) <= 0xB4000000; });
    for (const Side& side : {left_side(capsule), right_side(capsule)}) {
        Contact contact;
        if (contacts.m_count < 2 && segments_cross(from, to, side.from, side.to, contact)) add(contact);
    }
    if (contacts.m_count == 0 && inside && capsule_holds(capsule, from)) contacts.add_inside(middle_of(from, to));
}

void circle_meets_capsule(const Circle& circle, const Capsule& capsule, bool inside, Contacts& contacts) {
    const auto with_end = [&](const Circle& end, auto&& counts) {
        Contacts found;
        circle_meets_circle(circle.middle, circle.radius, end.middle, end.radius, false, found);
        for (uint32_t i = 0; i < found.m_count; ++i)
            if (counts(found.m_all[i])) add_apart(found.m_all[i], contacts);
    };
    with_end(top_of(capsule), is_upper);
    with_end(bottom_of(capsule), is_lower);
    for (const Side& side : {left_side(capsule), right_side(capsule)}) {
        Contacts found;
        segment_meets_circle(side.from, side.to, circle.middle, circle.radius, false, found);
        for (uint32_t i = 0; i < found.m_count; ++i) add_apart(found.m_all[i], contacts);
    }
    if (contacts.m_count != 0 || !inside) return;
    if (circle_holds(circle.middle, circle.radius, capsule.middle)) contacts.add_inside(capsule.middle);
    else if (capsule_holds(capsule, circle.middle)) contacts.add_inside(circle.middle);
}

void box_meets_capsule(const Bounds2& box, const Capsule& capsule, bool inside, Contacts& contacts) {
    const auto with_end = [&](const Circle& end, auto&& counts) {
        Contacts found;
        box_meets_circle(box, end.middle, end.radius, false, found);
        for (uint32_t i = 0; i < found.m_count; ++i)
            if (counts(found.m_all[i])) add_apart(found.m_all[i], contacts);
    };
    with_end(top_of(capsule), is_upper);
    with_end(bottom_of(capsule), is_lower);
    for (const Side& side : {left_side(capsule), right_side(capsule)}) {
        Contacts found;
        box_meets_segment(box, side.from, side.to, false, found);
        for (uint32_t i = 0; i < found.m_count; ++i) add_apart(found.m_all[i], contacts);
    }
    if (contacts.m_count != 0 || !inside) return;
    if (holds(box, capsule.middle)) contacts.add_inside(capsule.middle);
    else if (const Vector2 middle = middle_of(box.least, box.most); capsule_holds(capsule, middle)) contacts.add_inside(middle);
}

void turned_box_meets_segment(const TurnedBox& box, const Vector2& from, const Vector2& to, bool inside, Contacts& contacts) {
    if (near(from.x, to.x, kNear) && near(from.y, to.y, kNear)) return;
    const auto put_in = [&](const Vector2& v) { return Vector2{canonical(dot(v, box.across)), canonical(dot(v, box.up))}; };   // 0x00217CC0
    const Vector2 d = minus(to, from), half = times(box.size, 0.5f);
    const Vector2 center = put_in(minus(middle_of(to, from), box.middle)), along = put_in(d), start = minus(center, times(along, 0.5f));
    const float by_x = canonical(1.0f / along.x), by_y = canonical(1.0f / along.y);
    const float left = canonical(canonical(-half.x - start.x) * by_x), right = canonical(canonical(half.x - start.x) * by_x);
    const float top = canonical(canonical(half.y - start.y) * by_y), bottom = canonical(canonical(-half.y - start.y) * by_y);
    const float enter_x = left < right ? left : right, enter_y = bottom < top ? bottom : top, enter = enter_x > enter_y ? enter_x : enter_y;
    const float leave_x = left > right ? left : right, leave_y = bottom > top ? bottom : top, leave = leave_x < leave_y ? leave_x : leave_y;
    if (!(leave < 0.0f) && le_or_nan(enter, leave) && whole(enter) <= kOne) {   // as with an upright one: wholly inside there is no contact
        const Vector2 normal = over_length(left_of(d));
        const auto add = [&](float share) {
            const Vector2 at = plus(from, times(d, share));
            contacts.add(at, over_length(minus(at, box.middle)), normal);
            Contact& its = contacts.m_all[contacts.m_count - 1];
            its.m_share = share, its.m_says |= Contact::kShare;
        };
        if (!gt_or_nan(0.0f, enter)) add(enter);
        if (!gt_or_nan(0.0f, leave) && whole(leave) <= kOne) add(leave);
        return;
    }
    if (inside && start.x >= -half.x && start.x <= half.x && start.y >= -half.y && start.y <= half.y) contacts.add_inside(middle_of(from, to));
}

namespace {

// Of a turned box, as of a box, the middle of what is inside of it is told: from its own middle no side is crossed on the way there. @ 0x00213980
bool turned_box_holds(const TurnedBox& box, const Vector2& at) {
    Contacts crossed;
    turned_box_meets_segment(box, box.middle, at, true, crossed);
    return crossed.m_count == 0;
}
std::array<Vector2, 4> corners_of(const TurnedBox& box) {   // @ 0x002139E8
    const Vector2 across = times(times(box.across, 0.5f), box.size.x), up = times(times(box.up, 0.5f), box.size.y);
    const Vector2 left = minus(box.middle, across), right = plus(box.middle, across);
    return {minus(left, up), minus(right, up), plus(right, up), plus(left, up)};
}

}  // namespace

void turned_box_meets_circle(const TurnedBox& box, const Circle& circle, bool inside, Contacts& contacts) {
    const std::array<Vector2, 4> corners = corners_of(box);
    for (uint32_t i = 0; i < 4; ++i) {
        Contacts side;
        segment_meets_circle(corners[i], corners[(i + 1) % 4], circle.middle, circle.radius, false, side);
        for (uint32_t j = 0; j < side.m_count; ++j) contacts.m_all[contacts.m_count++] = side.m_all[j];
    }
    if (contacts.m_count != 0 || !inside) return;
    if (circle_holds(circle.middle, circle.radius, box.middle)) contacts.add_inside(box.middle);
    else if (turned_box_holds(box, circle.middle)) contacts.add_inside(circle.middle);
}

void turned_box_meets_box(const TurnedBox& box, const Bounds2& upright, bool inside, Contacts& contacts) {
    const std::array<Vector2, 4> corners = corners_of(box);
    for (uint32_t i = 0; i < 4; ++i) {
        Contacts side;
        box_meets_segment(upright, corners[i], corners[(i + 1) % 4], false, side);
        for (uint32_t j = 0; j < side.m_count; ++j) {
            Contact& its = contacts.m_all[contacts.m_count++] = side.m_all[j];
            std::swap(its.m_toward, its.m_normal);
        }
    }
    if (contacts.m_count != 0 || !inside) return;
    if (holds(upright, box.middle)) contacts.add_inside(box.middle);
    else if (turned_box_holds(box, upright.least)) contacts.add_inside(middle_of(upright.least, upright.most));
}

void turned_box_meets_capsule(const TurnedBox& box, const Capsule& capsule, bool inside, Contacts& contacts) {
    const std::array<Vector2, 4> corners = corners_of(box);
    for (uint32_t i = 0; i < 4; ++i) {
        Contacts side;
        segment_meets_capsule(corners[i], corners[(i + 1) % 4], capsule, false, side);
        for (uint32_t j = 0; j < side.m_count; ++j) contacts.m_all[contacts.m_count++] = side.m_all[j];
    }
    if (contacts.m_count != 0 || !inside) return;
    if (capsule_holds(capsule, box.middle)) contacts.add_inside(box.middle);
    else if (turned_box_holds(box, capsule.middle)) contacts.add_inside(capsule.middle);
}

void turned_box_meets_turned_box(const TurnedBox& a, const TurnedBox& b, bool inside, Contacts& contacts) {
    const std::array<Vector2, 4> corners = corners_of(b);
    for (uint32_t i = 0; i < 4; ++i) {
        Contacts side;
        turned_box_meets_segment(a, corners[i], corners[(i + 1) % 4], false, side);
        for (uint32_t j = 0; j < side.m_count; ++j) contacts.m_all[contacts.m_count++] = side.m_all[j];
    }
    if (contacts.m_count != 0 || !inside) return;
    if (turned_box_holds(a, b.middle)) contacts.add_inside(b.middle);
    else if (turned_box_holds(b, a.middle)) contacts.add_inside(a.middle);
}

uint32_t test_shapes(const Shape* a, const Matrix& a_place, const Shape* b, const Matrix& b_place, ShapeListener* listener, uint32_t flags) {
    if (!a || !b) return 0;
    const Pair* pair = nullptr;
    for (const Pair& each : kPairs)
        if (each.kinds == both(a->kind(), b->kind())) pair = &each;
    if (!pair) return 0;
    const Matrix *first = &a_place, *second = &b_place;
    if (a->kind() != pair->leads) std::swap(a, b), std::swap(first, second), flags |= kOtherSide;
    if (pair->with_polygons) return pair->with_polygons(static_cast<const PolygonsShape&>(*a), *first, *b, *second, listener, flags);
    const Matrix *still = first, *moved = second;
    if (pair->still == Pair::kSecond) std::swap(still, moved);
    Contacts contacts;
    const Vector2 by{canonical(moved->rows[0][3] - still->rows[0][3]), canonical(moved->rows[1][3] - still->rows[1][3])};   // 0x0020A780
    const bool inside = !(flags & kOutlinesOnly);
    if (pair->with_turned_box) {
        const auto& box = static_cast<const TurnedBoxShape&>(*a);
        pair->with_turned_box(b->kind() == ShapeKind::kTurnedBox ? turned_at(box, *first, *second, by) : turned_at(box, *first, by), *b, inside, contacts);
    }
    else pair->sums(*a, *b, by, inside, contacts);

    if (!listener) return contacts.m_count != 0 ? kTouched | kEnough : 0;   // 0x00208EFC
    const float z = canonical((first->rows[2][3] + second->rows[2][3]) * 0.5f);
    uint32_t answer = 0;
    for (uint32_t i = 0; i < contacts.m_count && !(answer & kEnough); ++i) {
        Contact contact = contacts.m_all[i];                              // 0x002177F8
        if (flags & kOtherSide) std::swap(contact.m_toward, contact.m_normal);
        contact.m_at = {canonical(contact.m_at.x + still->rows[0][3]), canonical(contact.m_at.y + still->rows[1][3]), canonical(contact.m_at.z + z)};
        answer |= listener->touched(ShapeListener::kNoEdge, contact);
    }
    return answer;
}

}  // namespace msr::game
