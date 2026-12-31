#include "game/collision/find_contact.h"

#include <utility>

#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/collision/polygon_tests.h"
#include "game/collision/shape_tests.h"
#include "game/collision/space.h"

namespace msr::game {

using crt::canonical;

uint32_t FirstTouch::touched(const Touch& touch) {
    m_touch = touch;
    return kTouched | kEnough;
}

namespace {

// Whether a touch is nearer to a place than another. The original leaves z out of the other places only. Inline in 0x006B93CC. @ 0x006C0A40
bool is_nearer(const Vector3& from, const Touch& touch, const Touch& than) {
    const auto squared_to = [&](const Vector3& at) {
        const float x = from.x - at.x, y = from.y - at.y, z = from.z;
        return x * x + y * y + z * z;
    };
    return squared_to(than.m_contact.m_at) - squared_to(touch.m_contact.m_at) > 0.0f;
}

}  // namespace

uint32_t NearestTouch::touched(const Touch& touch) {
    if (m_any && !is_nearer(m_from, touch, m_touch)) return 0;
    m_any = true;
    m_touch = touch;
    return kTouched;
}

uint32_t FarthestTouch::touched(const Touch& touch) {
    if (m_any && !is_nearer(m_from, m_touch, touch)) return 0;
    m_any = true;
    m_touch = touch;
    return kTouched;
}

uint32_t SoonestTouch::touched(const Touch& touch) {
    if (m_any && !(m_touch.m_contact.m_share - touch.m_contact.m_share > 0.0f)) return 0;
    m_any = true;
    m_touch = touch;
    return kTouched;
}

namespace {

template <size_t N> uint32_t keep(const Touch& touch, uint32_t& count, std::array<Touch, N>& touches) {
    if (count >= N) return kEnough;
    touches[count++] = touch;
    return count == N ? kTouched | kEnough : kTouched;
}

}  // namespace

uint32_t TouchList::touched(const Touch& touch) { return keep(touch, m_count, m_touches); }
uint32_t ShortTouchList::touched(const Touch& touch) { return keep(touch, m_count, m_touches); }
uint32_t TwelveTouches::touched(const Touch& touch) { return keep(touch, m_count, m_touches); }
uint32_t EightTouches::touched(const Touch& touch) { return keep(touch, m_count, m_touches); }
uint32_t FourTouches::touched(const Touch& touch) { return keep(touch, m_count, m_touches); }
uint32_t ThreeTouches::touched(const Touch& touch) { return keep(touch, m_count, m_touches); }
uint32_t TwoTouches::touched(const Touch& touch) { return keep(touch, m_count, m_touches); }

template <size_t N> uint32_t keep_nearest(const Vector3& from, const Touch& touch, uint32_t& count, std::array<Touch, N>& touches) {
    const auto squared_to = [&from](const Vector3& at) {
        const float x = canonical(from.x - at.x), y = canonical(from.y - at.y), z = canonical(from.z - at.z);
        return canonical(canonical(x * x + y * y) + z * z);
    };
    for (uint32_t i = 0; i < count; ++i) {
        if (touches[i].m_collider.get() != touch.m_collider.get()) continue;
        const float nearer = canonical(squared_to(touches[i].m_contact.m_at) - squared_to(touch.m_contact.m_at));
        if (nearer > 0) return touches[i] = touch, kTouched;
        if (nearer < 0) return 0;
    }
    return keep(touch, count, touches);
}
uint32_t NearestOfEach::touched(const Touch& touch) { return keep_nearest(m_from, touch, m_count, m_touches); }
uint32_t NearestOfEachOfTwelve::touched(const Touch& touch) { return keep_nearest(m_from, touch, m_count, m_touches); }

uint32_t NearestTouches::touched(const Touch& touch) {
    const uint32_t answer = keep(touch, m_count, m_touches);
    if (!(answer & kTouched) && is_nearer(m_from, touch, m_touches[m_count - 1])) m_touches[m_count - 1] = touch;
    for (uint32_t i = m_count - 1; i && is_nearer(m_from, m_touches[i], m_touches[i - 1]); --i) std::swap(m_touches[i], m_touches[i - 1]);
    return answer;
}

bool find_ground(Space& space, uint32_t layers, const Collider& thing, const Vector3& place, const GroundSearch& how, Vector3* stands_at, Touch* touch) {
    if (!thing.m_shape) return false;                  // FIX (A): the original reads through null
    const Bounds3 box = thing.m_shape->box(thing.m_shape->m_place);
    const Vector3& down = how.down;
    const float middle = (box.least.y + box.most.y) * 0.5f, highest = box.least.y + how.above;
    const float y = crt::ge_or_nan(middle, highest) ? highest : middle;
    const Vector3 back{down.x * how.back, down.y * how.back, down.z * how.back};
    const Vector3 from{canonical((box.least.x + box.most.x) * 0.5f + place.x + back.x), canonical(y + place.y + back.y),
                       canonical((box.least.z + box.most.z) * 0.5f + place.z + back.z)};
    const float length = (y - box.least.y) + how.below;
    Line line{plane::xy(from), {canonical(from.x + (down.x * length - back.x)), canonical(from.y + (down.y * length - back.y))}, {}};
    line.along = plane::minus(line.to, line.from);

    NearestTouch nearest(from);
    if (!space.test_line(layers, line, &nearest)) return false;
    Touch ground = nearest.m_touch;
    Contact& contact = ground.m_contact;
    const Vector3& normal = contact.m_normal;
    contact.m_toward = {-canonical(normal.x), -canonical(normal.y), -canonical(normal.z)};
    if (!(contact.m_says & Contact::kEdge)) ground.m_edge = ShapeListener::kNoEdge;
    contact.m_says |= Contact::kToward | Contact::kEdge;
    const Vector3& into = contact.m_toward;
    if (crt::gt_or_nan(-down.x * into.x + -down.y * into.y + -down.z * into.z, how.flattest)) return false;
    if (touch) *touch = ground;
    if (stands_at) *stands_at = {canonical(contact.m_at.x + 0.0f), canonical(contact.m_at.y + -box.least.y), canonical(contact.m_at.z + 0.0f)};
    return true;
}

bool colliders_touch(Collider& a, Collider& b) {
    for (Collider* each : {&a, &b})
        if (each->m_bounds_are_old) each->find_bounds();
    return overlap(a.m_bounds, b.m_bounds) && shapes_touch(a, b, 0);
}

bool shapes_touch(const Collider& a, const Collider& b, uint32_t flags) {
    const auto place = [](const Collider& each) { return each.m_shape ? product(each.m_place, each.m_shape->m_place) : each.m_place; };   // 0x001FDFD0
    return test_shapes(a.m_shape.get(), place(a), b.m_shape.get(), place(b), nullptr, flags) & kTouched;
}

bool wall_between(Space& space, const Vector2& a, const Vector2& b) {
    if (a.x == b.x && a.y == b.y) return false;
    SegmentShape between;
    between.m_from = a;
    between.m_to = b;
    TouchList touches;
    space.test_shape(kGeneric, between, Matrix{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}}, &touches);
    return touches.m_count & 1;
}

// FIX (A): the original reads through null for one of another shape, or of none.
Collider* polygons_at(const Space& space, uint32_t layers, const Vector2& point, const Collider* but) {
    Collider* last = nullptr;
    for (Collider* const each : space.m_colliders) {
        if (!(each->m_layers & layers) || each == but || !each->m_shape || each->m_shape->kind() != ShapeKind::kPolygons) continue;
        if (one_polygon_holds(static_cast<const PolygonsShape&>(*each->m_shape), point)) last = each;
    }
    return last;
}

}  // namespace msr::game
