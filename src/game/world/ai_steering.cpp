#include "game/world/ai_steering.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/edges.h"
#include "game/collision/find_contact.h"
#include "game/collision/line_tests.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/world/action_tags.h"
#include "game/world/character_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;
using plane::xy;

namespace {

float length(const Vector2& way) { return canonical(std::sqrt(plane::dot(way, way))); }

template <class T>
void take_one(std::optional<T>& kept, const std::optional<T>& given) {
    if (given) kept = given;
}

const std::vector<Vector3>* first_line(const std::optional<const LevelPath*>& path) {
    const LevelPath* const its = path.value_or(nullptr);
    return its && its->is_good && !its->lines.empty() ? &its->lines[0] : nullptr;
}

// Keeps the contact that is nearest to a place. vtable 0x006E75E8
class NearestOfShape : public ShapeListener {
 public:
    explicit NearestOfShape(const Vector3& from) : m_from(from) {}
    uint32_t touched(uint32_t, const Contact& contact) override {    // @ 0x006B9744
        const auto away = [this](const Vector3& at) {
            const float x = canonical(m_from.x - at.x), y = canonical(m_from.y - at.y), z = canonical(m_from.z - at.z);
            return x * x + y * y + z * z;
        };
        if (m_any && !(canonical(away(m_contact.m_at) - away(contact.m_at)) > 0)) return 0;
        m_any = true, m_contact = contact;
        return kTouched;
    }

    Contact m_contact;                               // +0x08
    bool m_any = false;                              // +0x34

 private:
    Vector3 m_from;                                  // +0x38
};

// @ 0x005CDD30
Vector2 nearest_on_line(const plane::Edge& edge, const Vector2& from) {
    const Vector2 along = plane::minus(edge.to, edge.from), way = plane::minus(from, edge.from);
    const float share = canonical(canonical(plane::dot(along, way)) / canonical(plane::dot(along, along)));
    return plane::plus(edge.from, plane::times(along, share));
}

}  // namespace

void SteeringMode::begins(Kind before) {
    FollowingMode::begins(before);
    m_speed = {0, 0};
}

void SteeringMode::take(const NavigationOrder& order, bool all) {
    FollowingMode::take(order, all);
    if (order.kind != Kind::kSteer) return;
    if (all) {
        m_to_steer = order;
        return;
    }
    take_one(m_to_steer.look, order.look);
    take_one(m_to_steer.how_much, order.how_much);
    take_one(m_to_steer.when_there, order.when_there);
    PathOrder& path = m_to_steer.follow;
    take_one(path.path, order.follow.path);
    take_one(path.type, order.follow.type);
    take_one(path.reached_at, order.follow.reached_at);
    take_one(path.looks_ahead, order.follow.looks_ahead);
    take_one(path.change_a_second, order.follow.change_a_second);
    take_one(path.looks_up, order.follow.looks_up);
    take_one(path.full_look_up_at, order.follow.full_look_up_at);
    take_one(path.most_look_up, order.follow.most_look_up);
    take_one(path.begins_toward, order.follow.begins_toward);
    take_one(path.radius_offset, order.follow.radius_offset);
    take_one(path.looks_to_path, order.follow.looks_to_path);
    take_one(path.ignores_collision, order.follow.ignores_collision);
    SteerOrder& its = m_to_steer.steer;
    const SteerOrder& given = order.steer;
    take_one(its.turns_back_by, given.turns_back_by);
    take_one(its.turns_back_below, given.turns_back_below);
    take_one(its.turns_at_once, given.turns_at_once);
    take_one(its.ends, given.ends);
    take_one(its.keeps_off, given.keeps_off);
    take_one(its.keeps_off_beyond, given.keeps_off_beyond);
    take_one(its.keeps_off_by, given.keeps_off_by);
    take_one(its.keeps_off_others, given.keeps_off_others);
    take_one(its.others, given.others);
    take_one(its.keeps_off_others_by, given.keeps_off_others_by);
    take_one(its.brakes_before, given.brakes_before);
    take_one(its.is_slow_after, given.is_slow_after);
    take_one(its.brakes_by, given.brakes_by);
    take_one(its.brakes_within, given.brakes_within);
    take_one(its.stops_at_last, given.stops_at_last);
    take_one(its.keeps_to_line, given.keeps_to_line);
    take_one(its.keeps_to_line_by, given.keeps_to_line_by);
    take_one(its.speed_off_line, given.speed_off_line);
}

// Where it looks is found anew in each step, whatever the order says.
void SteeringMode::step(float delta) {
    if (m_to_steer.look) m_look = *m_to_steer.look;
    if (m_to_steer.how_much) m_how_much = *m_to_steer.how_much;
    if (m_to_steer.when_there) m_when_there = *m_to_steer.when_there;
    if (!first_line(m_to_steer.follow.path) || action_has(*m_entity, "Ignore Follow Path")) {
        m_place = m_entity->place.place();
        return;
    }
    if (m_to_steer.steer.ends.value_or(true) && !m_has_next && is_there()) {
        m_share = m_how_much = 0;
        m_speed = {0, 0};
        forget_order();
        return;
    }
    const Vector2 here = xy(m_entity->place.place());
    if (is_there() && m_has_next) goes_on();
    m_way_there = plane::minus(m_to, here);
    steer(delta, here);
    m_look = {m_ahead.x > here.x ? 1.0f : -1.0f, 0, 0};
    if (m_its) look_up(here);
}

bool SteeringMode::turns_back(float below) const {
    constexpr float kSlow = 0.2f;
    const std::vector<Vector3>* const line = first_line(m_to_steer.follow.path);
    if (!line || line->size() != 2) return false;
    const auto direction = [](const Vector2& of) {
        const float length = std::sqrt(plane::dot(of, of));
        return length == 0.0f ? of : plane::times(of, canonical(1.0f / length));
    };
    if (!(canonical(plane::dot(direction(m_wanted_speed), direction(m_speed))) < below)) return false;
    const float slow = canonical(m_to_steer.how_much.value_or(0.0f) * kSlow);
    return canonical(slow * slow) < canonical(plane::dot(m_speed, m_speed));
}

void SteeringMode::steer(float delta, const Vector2& here) {
    constexpr int32_t kHeadsFor = 0x3F733333;        // 0.95
    constexpr float kFar = 500.0f;
    const SteerOrder& its = m_to_steer.steer;
    const Vector2 way = plane::minus(m_to, here), toward = plane::over_length(way);
    const float far = canonical(plane::dot(way, way));
    float wanted = m_to_steer.how_much.value_or(0.0f), most = m_to_steer.follow.change_a_second.value_or(0.0f);
    m_wanted_speed = plane::times(toward, wanted);
    Vector2 change = delta > 0 ? plane::times(plane::minus(m_wanted_speed, m_speed), canonical(1.0f / delta)) : Vector2{0, 0};
    const bool goes_back = turns_back(its.turns_back_below.value_or(0.0f));
    if (goes_back) {
        most = canonical(most * its.turns_back_by.value_or(1.0f));
        if (!its.turns_at_once.value_or(false)) change = plane::times(plane::over_length({-m_speed.x, -m_speed.y}), most);
    } else if (its.brakes_before.value_or(false)) {
        const float within = its.brakes_within.value_or(0.0f);
        if (far < within && plane::whole(plane::dot(m_speed, toward)) < kHeadsFor) {
            most = canonical(most * its.brakes_by.value_or(0.0f));
        } else if (its.is_slow_after.value_or(false) && canonical(plane::dot(m_way_there, m_way_there)) < within) {
            wanted = canonical(wanted * 0.5f);
            most = canonical(most * its.brakes_by.value_or(0.0f));
        }
    }
    const float keeps_off_with = most;
    if (const Vector3* const before = !goes_back && its.keeps_to_line.value_or(false) && m_is_narrow && m_before != kNowhere ? place_of(m_before) : nullptr) {   // FIX (A): without that place the original reads through null
        constexpr float kHardly = 0.1f;
        const float by = its.keeps_to_line_by.value_or(1.0f);
        const Vector2 line = plane::minus(m_to, xy(*before)), gone = plane::minus(here, xy(*before));
        const float side = canonical(gone.x * line.y - gone.y * line.x);
        if (canonical(side - kHardly) > 0 || canonical(side + kHardly) < 0) {
            most = canonical(most * by);
            wanted = canonical(wanted * its.speed_off_line.value_or(1.0f));
            const Vector2 back = side > 0 ? Vector2{-line.y, line.x} : Vector2{line.y, -line.x};
            change = plane::plus(change, plane::times(plane::over_length(back), by));
        }
    }
    if (const float much = length(change); most < much && much != 0) change = plane::times(change, canonical(most / much));
    m_speed = plane::plus(m_speed, plane::times(change, delta));
    const auto* const movement = dynamic_cast<const CCharacterMovement*>(m_entity->way(Way::kEnemyMovement));
    if (its.keeps_off.value_or(false) && far > its.keeps_off_beyond.value_or(0.0f) && movement) keep_off(delta, canonical(keeps_off_with * its.keeps_off_by.value_or(0.0f)), here, movement->stopping_too);
    if (its.keeps_off_others.value_or(false)) keep_off(delta, canonical(keeps_off_with * its.keeps_off_others_by.value_or(0.0f)), here, its.others.value_or(uint16_t{0}));
    const float now = length(m_speed);
    m_how_much = wanted < now ? wanted : now;
    if (wanted < now) m_speed = plane::times(plane::over_length(m_speed), m_how_much);
    m_place = plane::flat(!m_has_next && its.stops_at_last.value_or(true) ? m_to : plane::plus(here, plane::times(m_speed, kFar)));
}

// FIX (A): without a level, or for what has no shape, the original reads through null.
void SteeringMode::keep_off(float delta, float strength, const Vector2& here, uint16_t layers) {
    static const StringId kOwn("SteeringRepulsion");
    constexpr float kUnmet = 10.0f;
    auto* const collision = dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision));
    const Collider* const own = collision ? collision->find(kOwn) : nullptr;
    if (!own || !own->m_shape || !g_level_shapes) return;
    ShortTouchList touches;
    if (!g_level_shapes->m_space.test_shape(layers, *own->m_shape, own->m_place, &touches)) return;
    const auto* const circle = dynamic_cast<const CircleShape*>(own->m_shape.get());
    if (!circle) return;
    const float radius = circle->m_radius;
    const Vector3& place = m_entity->place.place();
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Touch& touch = touches.m_touches[i];
        const Collider* const other = touch.m_collider.get();
        if (!other || !other->m_shape) continue;
        const Vector3& at = touch.m_contact.m_at;
        const Vector2 away = touch.m_contact.m_says & Contact::kNormal ? xy(touch.m_contact.m_normal) : plane::over_length({canonical(place.x - at.x), canonical(place.y - at.y)});
        float far = kUnmet;
        if (const auto* const polygons = dynamic_cast<const PolygonsShape*>(other->m_shape.get())) {
            const Polygon* const polygon = polygon_of(*polygons, touch.m_edge);
            if (!polygon) continue;
            far = length(plane::minus(nearest_on_line(plane::edge_of(*polygon, touch.m_edge & 0xFFFF), here), here));
        } else {
            if (other->m_part == collision) continue;
            const Vector2 there{other->m_place.rows[0][3], other->m_place.rows[1][3]};
            NearestOfShape nearest(place);
            test_line({here, there, plane::minus(there, here)}, *other->m_shape, product(other->m_place, other->m_shape->m_place), &nearest);   // 0x001FDFD0
            if (nearest.m_any) far = length(plane::minus(xy(nearest.m_contact.m_at), here));
        }
        const float much = canonical(canonical(canonical(radius - far) * strength) / radius);
        m_speed = plane::plus(m_speed, plane::times(plane::times(away, much), delta));
    }
}

}  // namespace msr::game
