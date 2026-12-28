// What the ball does only as the Spider Ball: it holds on to a surface and goes along it. docs/movement.md, "The Spider Ball".
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <memory>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/world/audio_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/player_in_water.h"

namespace msr::game {

using crt::canonical;
using plane::Edge;
using plane::flat;
using plane::whole;
using plane::xy;

namespace {

constexpr float kNothing = 0x1.0624dep-10f;          // 0.001
constexpr uint32_t kOil = 2, kOilToo = 3;            // what an edge is made of

float dot(const Vector3& a, const Vector3& b) { return canonical(a.x * b.x + a.y * b.y + a.z * b.z); }
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 times(const Vector3& a, float by) { return {canonical(a.x * by), canonical(a.y * by), canonical(a.z * by)}; }
Vector3 against(const Vector3& a) { return {-a.x, -a.y, -a.z}; }
Vector3 over_length(const Vector3& of) { return times(of, canonical(1.0f / canonical(canonical(std::sqrt(dot(of, of))) + 0x1.a36e2ep-14f))); }   // and 0.0001. @ 0x00522F8C
bool near(const Vector3& a, const Vector3& b, float by) { return plane::near(a.x, b.x, by) && plane::near(a.y, b.y, by) && plane::near(a.z, b.z, by); }
bool near(const Vector2& a, const Vector2& b, float by) { return plane::near(a.x, b.x, by) && plane::near(a.y, b.y, by); }
bool is_oil(uint32_t made_of) { return made_of == kOil || made_of == kOilToo; }
float side(float of) { return static_cast<float>((of > 0) - (of < 0)); }
bool is_below_zero(float y) { return std::bit_cast<uint32_t>(y) > 0xB4000000; }   // by more than 1.2e-7

Matrix place_of(const Collider& of) { return of.m_shape ? product(of.m_place, of.m_shape->m_place) : of.m_place; }   // @ 0x001FDFD0
Vector3 middle_of(const Matrix& place) { return {place.rows[0][3], place.rows[1][3], place.rows[2][3]}; }

const PolygonsShape* polygons_of(const Collider* of) {
    return of && of->m_shape && of->m_shape->kind() == ShapeKind::kPolygons ? static_cast<const PolygonsShape*>(of->m_shape.get()) : nullptr;
}
const CircleShape* circle_of(const Collider* of) {
    return of && of->m_shape && of->m_shape->kind() == ShapeKind::kCircle ? static_cast<const CircleShape*>(of->m_shape.get()) : nullptr;
}
const Polygon* polygon_of(const PolygonsShape& polygons, uint32_t edge) {   // @ 0x00213924
    const uint32_t number = edge >> 16 & 0x7FFF;
    return number < polygons.m_polygons.size() ? polygons.m_polygons.begin() + number : nullptr;
}
uint32_t next_edge(const Polygon& polygon, uint32_t edge, bool forward) {   // a part of 0x006BE7EC, which gives its ends
    const uint32_t last = plane::edges_of(polygon) - 1;
    if (forward) return edge == last ? 0 : edge + 1;
    return edge == 0 ? last : edge - 1;
}
Vector3 normal_of(const Edge& edge) { return flat(plane::left_of(plane::minus(edge.to, edge.from))); }
Edge moved(const Edge& edge, const Vector2& by) { return {plane::plus(edge.from, by), plane::plus(edge.to, by)}; }
float goes_with(const Edge& edge, const Vector2& way) { return canonical(plane::dot(plane::minus(edge.to, edge.from), way)); }
float squared(const Vector2& of) { return canonical(plane::dot(of, of)); }

// The place on the endless line through an edge that is nearest to `at`, if it is between the edge's ends or hardly beyond one. @ 0x00213098
bool is_over(const Edge& edge, const Vector2& at, Vector2* there = nullptr) {
    const Vector2 d = plane::minus(edge.to, edge.from);
    const float share = canonical(plane::dot(d, plane::minus(at, edge.from)) / plane::dot(d, d));
    Vector2 found = plane::plus(edge.from, plane::times(d, share));
    if (!(0 <= share && share <= 1)) {
        if (near(found, edge.from, kNothing)) found = edge.from;
        else if (near(found, edge.to, kNothing)) found = edge.to;
        else return false;
    }
    if (there) *there = found;
    return true;
}

bool touches_line(uint32_t layers, const Vector2& from, const Vector2& to, NearestTouch& found) {
    return g_level_shapes->m_space.test_line(layers, {from, to, plane::minus(to, from)}, &found);
}

}  // namespace

bool CMorphBallMovement::has_spider_ball() const {
    static const StringId kSpiderBall("ITEM_SPIDER_BALL");
    const auto* const items = dynamic_cast<const CInventoryComponent*>(entity->way(Way::kInventory));
    return items && whole(items->amount(kSpiderBall)) >= whole(1.0f);
}

float CMorphBallMovement::flattest() const { return is_on_surface() ? spider_flattest : -0.3f; }

Vector3 CMorphBallMovement::surface_normal() const {
    const Vector3 at = entity->place.place();
    if (!m_polygon) {
        if (!kept_touch.m_collider) return {0, 1, 0};
        if (!in_air) return against(kept_touch.m_contact.m_toward);
        const Vector3 away = minus(at, kept_touch.m_contact.m_at);
        return over_length({away.x, away.y, 0});
    }
    if (is_over(m_on, xy(at))) return m_normal;
    if (is_over(m_next, xy(at))) return m_next_normal;
    const Vector2 corner = near(m_on.from, m_next.to, kNothing) ? m_on.from : m_on.to;
    return over_length(flat(plane::minus(xy(at), corner)));
}

Vector3 CMorphBallMovement::along_surface(bool as_on_ground) const {
    if (!is_on_surface()) return along_floor(!as_on_ground && in_air, kept_touch);
    const Vector3 up = surface_normal();
    return {canonical(up.y - up.z * 0.0f), canonical(up.z * 0.0f - up.x), canonical(up.x * 0.0f - up.y * 0.0f)};
}

Vector3 CMorphBallMovement::toward_ground() const { return is_on_surface() && kept_touch.m_collider ? kept_touch.m_contact.m_toward : kDown; }

bool CMorphBallMovement::may_hold(const Touch& touch) const {
    if (!(no_hold_seconds > 0)) return true;
    return holds_what_is_new && !(kept_touch.m_collider && touch.m_collider && near(kept_touch.m_contact.m_normal, touch.m_contact.m_normal, 0.1f));
}

// Left out: that it doesn't while the Energy Shield was just hit (0x005A47DC).
bool CMorphBallMovement::may_begin_to_hold(const Touch& touch) {
    const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife));
    if (!touch.m_collider || !may_hold(touch) || !life || life->cannot_be_hurt() || !(touch.m_collider->m_layers & m1C8)) return false;
    return !in_its_way(touch).m_collider;
}

Touch CMorphBallMovement::in_its_way(const Vector3& place, const Vector3& from) {
    const Collider* const its = usual_collider();
    if (!g_level_shapes || !its || !its->m_shape) return {};   // FIX (A): the original reads through null
    const std::unique_ptr<Shape> smaller = its->m_shape->copy();
    smaller->scale(0.97f);
    Matrix there = entity->place.matrix();
    there.rows[0][3] = place.x, there.rows[1][3] = place.y, there.rows[2][3] = place.z;
    NearestTouch found(from);
    g_level_shapes->m_space.test_shape(stopping, *smaller, there, &found);
    return found.m_touch;
}

Touch CMorphBallMovement::in_its_way(const Touch& on) {
    const CircleShape* const its = circle_of(usual_collider());
    if (!its) return {};                             // FIX (A): the original reads through null
    return in_its_way(minus(on.m_contact.m_at, times(on.m_contact.m_toward, its->m_radius)), ground.m_collider ? ground.m_contact.m_at : entity->place.place());
}

// What the original does with a touch that it is given has no effect: all give it an empty one.
bool CMorphBallMovement::find_surface(float below, const Vector3& down, Touch& found) {
    const Collider* const usual = usual_collider();
    if (!g_level_shapes || !usual) return false;     // FIX (A): the original reads through null
    return find_ground(g_level_shapes->m_space, m1C8, *usual, entity->place.place(), {down, below, std::numeric_limits<float>::max(), 40, spider_flattest}, nullptr, &found);
}

// It keeps the contact, and goes toward the nearer end of the edge until the stick says more. The edge's ends are taken as if its collider stood at 0, 0.
void CMorphBallMovement::hold(const Touch& touch) {
    if (gives_way(touch)) keep_touch(Touch());
    if (!touch.m_collider) return;
    const PolygonsShape* const polygons = polygons_of(touch.m_collider.get());
    keep_touch(touch);
    m_way_before = {0, 0, 0};
    const Polygon* const polygon = polygons ? polygon_of(*polygons, touch.m_edge) : nullptr;
    if (!polygon || (touch.m_edge & 0xFFFF) >= plane::edges_of(*polygon)) return;   // FIX (A): a polygon that isn't there
    const Vector2 at = xy(entity->place.place());
    const Edge edge = plane::edge_of(*polygon, touch.m_edge & 0xFFFF);
    const Vector2 from = plane::minus(edge.from, at), to = plane::minus(edge.to, at);
    const Vector2 nearer = squared(from) < squared(to) ? from : to;
    m_goes.x = nearer.x, m_goes.y = nearer.y;
}

void CMorphBallMovement::listen_to_what_it_meets() {
    if (Collider* const before = ground.m_collider.get()) before->remove(*this);
    std::erase_if(m_listens_to, [this](const Handle<Collider>& each) { return !each || each.get() == ground.m_collider.get(); });
    Collider* const now = m_meets.m_collider.get();
    if (!now) return;
    now->add(*this);
    if (std::ranges::none_of(m_listens_to, [now](const Handle<Collider>& each) { return each.get() == now; })) m_listens_to.push_back(m_meets.m_collider);
}

void CMorphBallMovement::begin_to_hold(const Touch& touch) {
    move_as(BallWay::kHolds, Looks::kFlashes);
    hold(touch);
    m_meets = touch;
    listen_to_what_it_meets();
}

// In the air the button is enough: it takes what is less than 20 under it, else to the right of it, else to the left. The first two of these ways are
// turned round in the original: up, and then right.
void CMorphBallMovement::look_for_something_to_hold() {
    look_like_spider(true, true);
    if (!in_air) return;
    Touch found;
    if (!find_surface(20, {0, 1, 0}, found) && !find_surface(20, {1, 0, 0}, found) && !find_surface(20, {-1, 0, 0}, found)) return;
    if (!may_begin_to_hold(found)) return;
    hold(found);
    m_meets = found;
    listen_to_what_it_meets();
    keep_touch(found);
    move_as(m_made_of == kOil ? BallWay::kSlides : BallWay::kHolds, Looks::kFlashes);
}

// What it is on was changed or is gone: it looks for what else is there, and holds the place without it.
void CMorphBallMovement::collider_changed(const Collider& which, bool only_layers) {
    if (!is_on_surface()) return;
    if (only_layers && (which.m_layers & m1C8)) return;
    const Collider* const its = ground.m_collider.get();
    Touch found;
    if (find_surface(5, its ? ground.m_contact.m_toward : kDown, found) && !gives_way(found)) {
        m_lost_it = false;
        m_edge = kNoEdge;
        keep_touch(found);
        return;
    }
    m_lost_it = true;
    CPlayerMovement::keep_touch(Touch());
    find_ground_below();
}

// --- what counts of all that it touches in a move ---

bool CMorphBallMovement::stops_at(const Touch& touch) {
    if (!touch.m_collider) return false;
    if (!(touch.m_collider->m_layers & m1C8)) return true;
    const bool stops = goes_on_to(touch);
    m_has_met |= stops;
    return stops;
}

// Of two edges the one that lies more against the way it stood until now is where it goes on.
bool CMorphBallMovement::goes_on_to(const Touch& touch) {
    const auto nothing_there = [&] { return !(touch.m_collider->m_layers & kCharacterFrozen) || !in_its_way(touch).m_collider; };
    if (!m_has_met) {
        if (!nothing_there()) return false;
        m_meets = touch;
        return true;
    }
    const PolygonsShape* const polygons = polygons_of(m_meets.m_collider.get());
    if (!polygons != !m_polygon) return true;
    const Vector3 &stood = kept_touch.m_contact.m_normal, &meets = m_meets.m_contact.m_normal;
    if (m_polygons != polygons && dot(touch.m_contact.m_normal, stood) <= dot(meets, stood)) return true;
    const Collider *const kept = kept_touch.m_collider.get(), *const its = touch.m_collider.get();
    if (kept && its->m_shape.get() == kept->m_shape.get()) {
        const PolygonsShape* const same = polygons_of(its);
        if (!same || !m_polygon || (polygon_of(*same, touch.m_edge) == m_polygon && (touch.m_edge & 0xFFFF) == m_edge)) return true;
    } else if (const Collider* const met = m_meets.m_collider.get(); kept && (!met || met->m_shape.get() != kept->m_shape.get())) {
        const auto differs = [](float a, float b) { return std::abs(canonical(a - b)) >= kNothing; };
        if (differs(meets.x, stood.x) || differs(meets.y, stood.y) || differs(meets.z, stood.z)) return true;
    }
    if (!nothing_there()) return false;
    m_meets = touch;
    return true;
}

// --- where it is on the outline ---

bool CMorphBallMovement::find_edges(const Touch& given, bool goes_on) {
    const Touch touch = given;                       // it may be what is kept
    const Collider* const on = touch.m_collider.get();
    const PolygonsShape* const polygons = polygons_of(on);
    const Polygon* const polygon = polygons ? polygon_of(*polygons, touch.m_edge) : nullptr;
    const uint32_t touched = touch.m_edge & 0xFFFF;
    if (!polygon || touched >= plane::edges_of(*polygon)) return forget_edges(), false;
    m_polygons = polygons, m_polygon = polygon;
    const bool oils = is_on_surface() && in_oil_seconds > 0;
    const Vector3 goes = oils ? plus(times(kDown, 3), touch.m_contact.m_toward) : m_goes;
    if (dot(m_goes, m_goes) > 0 || oils) {
        const uint32_t now = m_edge == kNoEdge ? touched : m_edge;
        // FIX (A): an edge that isn't there any more, for which the original reads what lies behind the list
        m_goes_forward = now < polygon->m_corners.size() && 0 <= goes_with(plane::edge_of(*polygon, now), xy(goes));
    } else {
        goes_on = false;
    }
    const Vector2 by = xy(middle_of(place_of(*on)));
    const auto edge = [&](uint32_t which) { return moved(plane::edge_of(*polygon, which), by); };
    const auto after = [&](uint32_t which) { return next_edge(*polygon, which, m_goes_forward); };
    m_edge = touched;
    m_on = edge(m_edge);
    m_next = edge(after(m_edge));
    const auto go_on = [&] {
        m_on = m_next;
        m_edge = after(m_edge);
        m_next = edge(after(m_edge));
    };
    const Vector2 at = xy(entity->place.place());
    const CircleShape* const its = circle_of(usual_collider());
    Vector2 there{0, 0};
    if (goes_on && its && is_over(m_next, at, &there)) {   // FIX (A): without a circle the original reads through null
        const float reach = canonical(its->m_radius + 2);
        if (squared(plane::minus(at, there)) < canonical(reach * reach)) go_on();
    }
    if (!is_over(m_on, at)) {                        // at a corner: which of the two edges is meant is up to what it touches
        const auto touches = [&](const Vector2& corner) {
            const Vector3& where = touch.m_contact.m_at;
            return std::abs(canonical(corner.x - where.x)) < 0.1f && std::abs(canonical(corner.y - where.y)) < 0.1f;
        };
        const auto ahead = [&](const Edge& of) { return m_goes_forward ? of.to : of.from; };
        if (!touches(ahead(m_on))) {
            const uint32_t back = next_edge(*polygon, m_edge, !m_goes_forward);
            if (const Edge before = edge(back); touches(ahead(before))) m_next = m_on, m_on = before, m_edge = back;
            else if (touches(ahead(m_next))) go_on();
        }
    }
    m_normal = normal_of(m_on), m_next_normal = normal_of(m_next);
    m_next_edge = after(m_edge);
    m_made_of = polygon->m_corners.begin()[m_edge].m_surface, m_next_made_of = polygon->m_corners.begin()[m_next_edge].m_surface;
    return true;
}

void CMorphBallMovement::turn_contacts(uint32_t edge, const Contact& to) {
    for (Touch* const each : {&kept_touch, &ground}) each->m_edge = edge, each->m_contact = to;
}

void CMorphBallMovement::put_on(const Vector2& at, const Vector2& away, float radius, float depth) {
    entity->place.put_at({canonical(at.x + canonical(away.x * radius)), canonical(at.y + canonical(away.y * radius)), depth});
}

// Right on the edge under it, or the next one; round a corner it turns about it. Too far from both, it lets go.
void CMorphBallMovement::stay_on_surface() {
    const Collider* const on = kept_touch.m_collider.get();
    const CircleShape* const its = circle_of(usual_collider());
    if (!on || !its) return;
    m_at_corner = false;
    const Vector2 at = xy(entity->place.place());
    const Matrix place = place_of(*on);
    if (!m_polygon) {
        const auto* const other = circle_of(on);
        if (!other) return stay_on_box(*its, *on);
        const Vector3 middle = middle_of(place), away = over_length(minus(entity->place.place(), middle));
        entity->place.put_at(plus(middle, times(away, canonical(its->m_radius + other->m_radius))));
        m_at_corner = true;
        return;
    }
    const float depth = canonical(m_polygon->m18 + place.rows[2][3]);
    Contact contact = kept_touch.m_contact;
    Vector2 there{0, 0};
    const bool on_first = is_over(m_on, at, &there);
    if (on_first || is_over(m_next, at, &there)) {
        const float reach = canonical(its->m_radius + 30);
        if (!(squared(plane::minus(at, there)) < canonical(reach * reach))) return move_as(BallWay::kRolls, Looks::kStays);
        const Vector3 away = normal_of(on_first ? m_on : m_next);
        put_on(there, xy(away), its->m_radius, depth);
        if (on_first) return;
        contact.m_toward = {-away.x, -away.y, 0};
        contact.m_says |= Contact::kToward | Contact::kEdge;
        return turn_contacts(kept_touch.m_edge, contact);
    }
    const Vector2 touched = xy(contact.m_at);
    const Vector2 corner = squared(plane::minus(m_on.from, touched)) < squared(plane::minus(m_on.to, touched)) ? m_on.from : m_on.to;
    const Vector3 away = over_length(flat(plane::minus(at, corner)));
    contact.m_at = flat(corner);
    contact.m_toward = against(away);
    contact.m_says |= Contact::kAt | Contact::kToward | Contact::kEdge;
    turn_contacts(kept_touch.m_edge, contact);
    put_on(corner, xy(away), its->m_radius, depth);
    m_at_corner = true;
}

void CMorphBallMovement::stay_on_box(const CircleShape& its, const Collider& on) {
    const Vector2 at = xy(entity->place.place());
    const Matrix place = place_of(on);
    const Vector2 middle{place.rows[0][3], place.rows[1][3]};
    const auto* const box = on.m_shape && on.m_shape->kind() == ShapeKind::kBox ? static_cast<const BoxShape*>(on.m_shape.get()) : nullptr;
    const Vector2 least = box ? plane::plus(box->m_least, middle) : Vector2{0, 0}, most = box ? plane::plus(box->m_most, middle) : Vector2{0, 0};
    const Vector3 down = kept_touch.m_contact.m_toward;
    Touch found;
    const bool finds = find_surface(20, down, found);
    if (finds && (!box || (least.x <= at.x && at.x <= most.x) || (least.y <= at.y && at.y <= most.y))) {
        entity->place.put_at(minus(found.m_contact.m_at, times(down, its.m_radius)));
        return keep_touch(found);
    }
    if (!box) return;
    m_at_corner = true;
    Vector2 corner{0, 0};
    float nearest = std::numeric_limits<float>::max();
    for (const Vector2& each : {least, Vector2{least.x, most.y}, most, Vector2{most.x, least.y}}) {   // @ 0x00213C08
        const float far = squared(plane::minus(at, each));
        if (far < nearest) nearest = far, corner = each;
    }
    const Vector2 away = plane::over_length(plane::minus(at, corner));
    put_on(corner, away, its.m_radius, place.rows[2][3]);
    Contact contact = kept_touch.m_contact;
    contact.m_at = flat(corner);
    contact.m_toward = {-away.x, -away.y, 0};
    contact.m_says |= Contact::kAt | Contact::kToward;
    turn_contacts(kNoEdge, contact);
}

// It turned about a corner into another wall.
void CMorphBallMovement::push_out_of_corner() {
    if (!m_at_corner) return;
    const auto touched = [this] { return in_its_way(entity->place.place(), ground.m_contact.m_at); };
    const Touch found = touched();
    const CircleShape* const its = circle_of(usual_collider());
    if (!found.m_collider || !its) return;
    const Contact& contact = found.m_contact;
    entity->place.put_at(plus(contact.m_at, times(contact.m_normal, its->m_radius)));
    if (touched().m_collider) entity->place.put_at(minus(contact.m_at, times(contact.m_toward, its->m_radius)));
}

// --- oil, on which it slides down ---

// It is heard as it comes to oil (0x0033DD80) and leaves it (0x0033D5F4).
void CMorphBallMovement::find_oil() {
    static const StringId kOut("actors/morphball/spiderball_oil_out_01.wav"), kOtherOut("actors/morphball/spiderball_oil_out_02.wav");
    static const StringId kIn("actors/morphball/spiderball_oil_in_01.wav"), kOtherIn("actors/morphball/spiderball_oil_in_02.wav");
    const auto sound = [this](const StringId& one, const StringId& other, float volume, float pitch) { sound_of(*entity, any_of({&one, &other}), {.volume = volume, .near = 500, .far = 50000, .pitch = pitch}); };
    if (m_at_corner) {
        const bool oils = is_on_surface() && in_oil_seconds > 0 && !m_lost_it;
        if (oils ? is_below_zero(m_next_normal.y) : is_below_zero(m_normal.y) && m_next_made_of == kOil) {
            m_lost_it = true;
            sound(kOut, kOtherOut, 0.65f, 1.3f);
            if (!(is_on_surface() && in_oil_seconds > 0)) splash_oil();
            return;
        }
    }
    if (!is_oil(m_made_of) || !may_hold(kept_touch)) return;
    in_oil_seconds = oil_seconds;
    if (whole(m_normal.y) >= whole(0.7f)) return move_as(BallWay::kHolds, Looks::kFlashes);
    const bool comes_to_it = moves_as != BallWay::kSlides;
    if (std::bit_cast<uint32_t>(m_normal.y) <= 0xBC23D70A) {   // -0.01: all but what is overhead
        if (comes_to_it) splash_oil(), sound(kIn, kOtherIn, 0.55f, 1);
        return move_as(BallWay::kSlides, Looks::kFlashes);
    }
    m_lost_it = true;
    if (comes_to_it && m_made_of == kOil) splash_oil(), sound(kOut, kOtherOut, 0.65f, 1.3f);
}

void CMorphBallMovement::slide_on_oil() {
    constexpr float kPull = 15000, kPullAlong = 25000, kPullFromOther = 5000;
    const Vector3& up = ground.m_contact.m_normal;
    const float to = m_way.x;
    bool back = false;
    float pull = kPull;
    const bool is_steep = whole(up.y) <= whole(0.7f), goes_down = is_steep && ((0 < to && 0 < up.x) || (to < 0 && up.x < 0));
    if (is_steep && !goes_down) {
        back = (0 < to && up.x < 0) || (to < 0 && 0 < up.x);
        if (!back && !is_oil(m_made_of)) pull = kPullFromOther;
    } else {
        if (goes_down) pull = kPullAlong;
        if (!is_oil(m_made_of)) move_as(BallWay::kHolds, Looks::kFlashes), pull = 0;
    }
    if (slides_back != back) end_rolling_sound();
    slides_back = back;
    added = plus(added, times(kDown, pull));
}

// --- the step ---

float CMorphBallMovement::turn_of(const Collider& of) {
    const Matrix place = place_of(of);
    return crt::f32_atan2(place.rows[1][1], place.rows[0][1]);
}

float CMorphBallMovement::ride_along() {
    const Collider* const on = kept_touch.m_collider.get();
    if (!on) return 0;
    const float now = turn_of(*on), turned = canonical(now - m_ground_angle);
    m_ground_angle = now;
    const CircleShape *const round = circle_of(on), *const its = circle_of(collider());
    if (!round || !its) return 0;
    const Vector3 middle = middle_of(place_of(*on)), off = over_length(minus(entity->place.place(), middle));
    const float angle = canonical(crt::f32_atan2(off.y, off.x) + turned);
    const Vector3 away{crt::f32_cos(angle), crt::f32_sin(angle), 0};
    entity->put_at(plus(middle, times(away, canonical(round->m_radius + its->m_radius))));
    Contact contact = kept_touch.m_contact;
    contact.m_at = plus(middle, times(away, round->m_radius));
    contact.m_toward = against(away), contact.m_normal = away;
    contact.m_says |= Contact::kAt | Contact::kNormal | Contact::kToward;
    turn_contacts(kNoEdge, contact);
    return turned;
}

void CMorphBallMovement::step_on_surface(float delta) {
    if (moves_as != BallWay::kSlides) spider_seconds = canonical(spider_seconds + delta);
    stay_on_surface();
    push_out_of_corner();
    moves_as == BallWay::kSlides ? show_oil() : show_dust();
    if (!m_holds_on) move_as(BallWay::kRolls, Looks::kFlashes);
}

// Away from what it is on, less strongly to the side and downward, and it doesn't take the same wall again at once.
void CMorphBallMovement::jump_off(float speed_up) {
    if (!kept_touch.m_collider) return;
    const Vector3 away = against(kept_touch.m_contact.m_toward), normal = kept_touch.m_contact.m_normal;
    Vector3 up = one_of_eight(away);
    move_as(BallWay::kRolls, Looks::kStays);
    set_holds_on(true);
    float share = 1;
    if (whole(up.y) > whole(0.7f)) {
        if (near(away, normal, kNothing) || whole(away.y) > whole(0.9f)) up.x = 0, up.y = 1;
    } else if (up.y < 0) {
        share = 0.5f;
    }
    up.x = canonical(up.x * 0.5f), up.y = canonical(up.y * share);
    speed = times(up, speed_up);
    no_hold_seconds = is_slowed() ? 0.04f : 0.01f;
    holds_what_is_new = true;
    loses_speed = false, loses_on_ground = loses_once_turned = true;
    constexpr uint16_t kActions = uint16_t(PlayerAction::kJump) | uint16_t(PlayerAction::kMove) | uint16_t(PlayerAction::kLook);
    if (whole(up.y) < whole(0.95f))
        if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore_for(0.2f, {.actions = kActions, .to_right = true, .to_left = true}, false);
    jumped_off = stops_once_it_holds = true;
}

// --- the stick ---

bool CMorphBallMovement::follow_stick(float& much) {
    constexpr float kNear = 41.5f, kFar = 50;        // a ball is 40 wide from its middle: the line begins just outside
    const Vector2 raw = stick_taken;
    const auto strongest = [&] { return std::abs(raw.x) > std::abs(raw.y) ? std::abs(raw.x) : std::abs(raw.y); };
    const auto along_of = [](const Touch& touch) { return Vector2{-touch.m_contact.m_toward.y, touch.m_contact.m_toward.x}; };
    const float as_before = canonical(plane::dot(raw, stick_followed));
    Vector2 along = kept_touch.m_collider ? along_of(kept_touch) : Vector2{1, 0}, stick = raw;
    float goes;
    if (std::bit_cast<uint32_t>(as_before) > 0xBF000000 && whole(since_turned) < whole(0.2f) && dot(m_way_before, m_way_before) > 0) {   // -0.5
        goes = m_way_before.x = -m_way_before.x;     // the stick was turned round, so the ball turns round, however it lies by now
        stick = plane::times(along, goes);
        much = std::abs(goes);
    } else {
        goes = canonical(plane::dot(along, stick));
        much = strongest();
    }
    bool met_another = false;
    if (g_level_shapes && !near(stick, Vector2{0, 0}, kNothing)) {   // what it is pushed against is what it goes on along
        const Vector3 at = entity->place.place();
        const Vector2 way = plane::over_length(stick), near_by = plane::times(way, kNear);
        const Vector2 from = plane::plus(xy(at), near_by), to = plane::minus(plane::plus(from, plane::times(way, kFar)), near_by);
        NearestTouch found(at);
        if (touches_line(stopping_too, from, to, found)) {
            const Touch& touch = found.m_touch;
            met_another = !kept_touch.m_collider || polygons_of(kept_touch.m_collider.get()) != polygons_of(touch.m_collider.get());
            if (met_another && !gives_way(touch)) {
                along = along_of(touch);
                goes = canonical(plane::dot(along, stick));
                much = strongest();
                keep_touch(touch);
            }
        }
    }
    if (whole(std::abs(goes)) < whole(kNothing) && much != 0) {
        if (whole(as_before) > whole(0.5f) && dot(m_way_before, m_way_before) > 0) goes = m_way_before.x, much = std::abs(goes);
        else if (!kept_touch.m_collider) much = std::abs(raw.x > 0 ? raw.x : raw.y);
        else if (g_level_shapes && !choose_edge(along, stick, met_another, goes, much)) return false;
    }
    if (0 < plane::dot(stick, stick)) stick_followed = raw;
    const float x = canonical(side(goes) * much);
    m_way = times({x, 0, 0}, canonical(1.0f / canonical(canonical(std::sqrt(canonical(x * x))) + 0x1.a36e2ep-14f)));   // 0.0001
    return true;
}

bool CMorphBallMovement::choose_edge(const Vector2& along, const Vector2& stick, bool met_another, float& goes, float& much) {
    constexpr float kNear = 41.5f, kFar = 50, kVeryFar = 400;
    const Vector3 place = entity->place.place();
    const Vector2 at = xy(place);
    const auto by_stick = [&](const Edge& edge) {
        goes = goes_with(edge, stick);
        if (goes == 0) much = 0;
        else much = std::abs(stick_taken.x) > std::abs(stick_taken.y) ? std::abs(stick_taken.x) : std::abs(stick_taken.y);
    };
    // What is nearest on both sides of it: a wall there is taken as the next edge.
    const auto find_walls = [&] {
        NearestTouch right(place), left(place);
        const Vector2 far = plane::times(along, kVeryFar);
        const bool to_right = touches_line(stopping_too, at, plane::plus(at, far), right), to_left = touches_line(stopping_too, at, plane::minus(at, far), left);
        if (!to_right && !to_left) return false;
        const Contact& its = to_right && !(to_left && !(left.m_touch.m_contact.m_share > right.m_touch.m_contact.m_share)) ? right.m_touch.m_contact : left.m_touch.m_contact;
        m_next_normal = its.m_normal;
        const Vector2 half{m_next_normal.y, -m_next_normal.x}, there = xy(its.m_at);
        m_next = {plane::minus(there, half), plane::plus(there, half)};
        return true;
    };
    const Collider* const on = kept_touch.m_collider.get();
    const PolygonsShape* const polygons = polygons_of(on);
    if (!polygons) {
        if (find_walls()) by_stick(m_next);
        else if (on->m_shape && on->m_shape->kind() == ShapeKind::kBox) goes = along_box(static_cast<const BoxShape&>(*on->m_shape), stick);
        else by_stick(m_on);
        return true;
    }
    NearestTouch found(place);
    const Vector2 near_by = plane::times(along, kNear), beyond = plane::times(along, kFar);
    const Vector2 right = plane::plus(at, near_by), left = plane::minus(right, plane::times(near_by, 2));
    const bool finds = touches_line(stopping_too, right, plane::minus(plane::plus(right, beyond), near_by), found) ||
                       touches_line(stopping_too, left, plane::plus(plane::minus(left, beyond), near_by), found);
    const Polygon* const polygon = polygon_of(*polygons, kept_touch.m_edge);
    if (!polygon) return true;
    const uint32_t under = kept_touch.m_edge & 0xFFFF;
    if (under >= plane::edges_of(*polygon)) {
        forget_edges();
        takes_stick = true;
        return false;
    }
    m_on = plane::edge_of(*polygon, under);
    m_normal = normal_of(m_on);
    const PolygonsShape* const other = finds ? polygons_of(found.m_touch.m_collider.get()) : nullptr;
    const Polygon* const its = other ? polygon_of(*other, found.m_touch.m_edge) : nullptr;
    if (its && !gives_way(found.m_touch)) {
        keep_touch(found.m_touch);
        m_next = plane::edge_of(*its, found.m_touch.m_edge & 0xFFFF);
        m_next_normal = normal_of(m_next);
    } else if (!find_walls()) {                      // the next edge round the nearer corner that lies another way
        const Vector2 touched = xy(kept_touch.m_contact.m_at), to_first = plane::minus(m_on.from, touched), to_second = plane::minus(m_on.to, touched);
        const Vector2 way = squared(to_first) < squared(to_second) ? to_first : to_second;
        uint32_t edge = under;
        do {
            edge = next_edge(*polygon, edge, goes_with(plane::edge_of(*polygon, edge), way) > 0);
            m_next = plane::edge_of(*polygon, edge);
            m_next_normal = normal_of(m_next);
        } while (std::abs(canonical(m_next_normal.x - m_normal.x)) < 0x1.4f8b58p-17f && std::abs(canonical(m_next_normal.y - m_normal.y)) < 0x1.4f8b58p-17f && edge != under);
    }
    by_stick(m_next);
    if (met_another && !finds) goes = -goes;
    if (goes == 0 && met_another && finds) by_stick(m_on);
    return true;
}

// Toward the nearer of the two corners of that side.
float CMorphBallMovement::along_box(const BoxShape& box, const Vector2& stick) const {
    const Matrix place = place_of(*kept_touch.m_collider.get());
    const Vector2 middle{place.rows[0][3], place.rows[1][3]}, least = plane::plus(box.m_least, middle), most = plane::plus(box.m_most, middle);
    const Vector2 normal = xy(kept_touch.m_contact.m_normal), at = xy(kept_touch.m_contact.m_at);
    const float goes = canonical(plane::dot(normal, stick));
    if (std::abs(normal.x) > 0.8f) {
        const float way = canonical(side(-normal.x) * goes);
        return std::abs(canonical(least.y - at.y)) < std::abs(canonical(most.y - at.y)) ? -way : way;
    }
    const float way = canonical(side(-normal.y) * goes);
    return std::abs(canonical(most.x - at.x)) > std::abs(canonical(least.x - at.x)) ? -way : way;
}

}  // namespace msr::game
