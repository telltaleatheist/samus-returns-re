// How a Gamma Metroid finds a wall on its way, up or down, and climbs it where it stands right for that. docs/gamma.md.
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/edges.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/world/action_tags.h"
#include "game/world/attack_settings.h"
#include "game/world/character_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_climb.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr uint32_t kLayers = 3;
constexpr int32_t kUpright = 0x3F7AE148;             // 0.98
constexpr uint32_t kUprightBelow = 0xBF7AE148;       // -0.98, compared as a number without a sign: only what is less gets past it
constexpr float kMayDiffer = 20.0f;

enum class Wall { kNone, kUp, kDown, kTooMuch };
struct Found {
    Wall wall = Wall::kNone;
    int32_t meters = 0;                              // 2, 3 or 4, of one that it can climb
    float distance = 0x1.fffffep127f;                // by left and right
};

// The height of a wall that it can climb, or 0.
int32_t meters_of(float height) {
    for (const int32_t meters : {2, 3, 4})
        if (canonical(height - kMayDiffer) <= float(meters) * 100.0f && float(meters) * 100.0f <= canonical(height + kMayDiffer)) return meters;
    return 0;
}

const PolygonsShape* polygons_of(const Touch& touch) { return touch.m_collider ? dynamic_cast<const PolygonsShape*>(touch.m_collider.get()->m_shape.get()) : nullptr; }

bool is_steep(const plane::Edge& edge) { return plane::whole(std::fabs(plane::left_of(plane::minus(edge.to, edge.from)).x)) > kUpright; }

}  // namespace

float wall_height(const Polygon& polygon, uint32_t number, float foot) {
    constexpr float kSame = 0.001f;
    const uint32_t count = plane::edges_of(polygon);
    plane::Edge first = plane::edge_of(polygon, number), last = first;
    uint32_t before = number == 0 ? count - 1 : number - 1, after = number == count - 1 ? 0 : number + 1;
    // FIX (A): the original goes round for good where all of them are steep
    for (uint32_t i = 0; i < count && is_steep(plane::edge_of(polygon, before)); ++i, before = before == 0 ? count - 1 : before - 1) first = plane::edge_of(polygon, before);
    for (uint32_t i = 0; i < count && is_steep(plane::edge_of(polygon, after)); ++i, after = after == count - 1 ? 0 : after + 1) last = plane::edge_of(polygon, after);
    const auto up = [&](uint32_t of) { const plane::Edge edge = plane::edge_of(polygon, of); return plane::left_of(plane::minus(edge.to, edge.from)).y; };
    const auto looks_down = [](float y) { return uint32_t(plane::whole(y)) > kUprightBelow; };
    const float up_before = up(before), up_after = up(number == count - 1 ? 0 : number + 1);   // of the next one, steep or not: the original doesn't look again further on
    const float low_first = std::fmin(first.from.y, first.to.y), high_first = std::fmax(first.from.y, first.to.y);
    const float low_last = std::fmin(last.from.y, last.to.y), high_last = std::fmax(last.from.y, last.to.y);
    float height = 0;
    bool hangs = false;                              // it begins over the ground: the way to there counts too
    if (plane::near(high_first, high_last, kSame)) {
        if (plane::whole(up_before) <= kUpright && plane::whole(up_after) <= kUpright) return 0;
        height = std::fabs(canonical(high_first - low_last));
        hangs = looks_down(up_before) || looks_down(up_after);
    } else if (high_first > high_last) {
        if (plane::whole(up_before) <= kUpright) return 0;
        height = std::fabs(canonical(high_first - low_last));
        hangs = looks_down(up_after);
    } else {
        height = std::fabs(canonical(high_last - low_first));
        hangs = looks_down(up_before);
    }
    return hangs ? canonical(std::fabs(canonical(low_last - foot)) + height) : height;
}

namespace {

// The nearest to a place that a line from there meets, unless that is a block. False without one.
bool meets(const Vector3& from, const Vector2& to, NearestTouch& nearest) {
    const Vector2 start = plane::xy(from);
    return g_level_shapes->m_space.test_line(kLayers, {start, to, plane::minus(to, start)}, &nearest) && nearest.m_touch.m_collider.get() != nullptr;
}

// The first wall on its path that way, or where the path ends at a drop. @ 0x005ADA64
Found find_wall(const CGammaAIComponent& ai, const Vector3& way) {
    constexpr float kPast = 10.0f, kHigher = 100.0f, kAhead = 300.0f, kDeep = -500.0f;
    const float side = way.x;
    Found found;
    const CEntity& own = *ai.entity;
    if (action_has(own, "Climbing") || action_has(own, "Turn") || is_turning(own)) return found;
    if (ai.m_path.lines() == 0 || !g_level_shapes) return found;
    const auto* const moves = dynamic_cast<const CCharacterMovement*>(own.way(Way::kMovement));
    const Vector3 here = own.place.place();
    const float half = moves ? moves->half_side() : 0;
    Vector2 end = side > 0 ? ai.m_path.line(ai.m_path.lines() - 1).to : ai.m_path.line(0).from;
    const float edge_at = side > 0 ? canonical(end.x + half) : canonical(end.x - half);
    end.x = side > 0 ? canonical(edge_at + kPast) : canonical(edge_at - kPast);
    const auto far = [&](float x) { return std::fabs(canonical(x - here.x)); };

    const Vector3 higher{here.x, canonical(here.y + kHigher), here.z};
    NearestTouch low(here), high(higher);
    const auto counts = [](const NearestTouch& touch) { return touch.m_touch.m_collider.get()->m_whose != Whose::kBlocks; };
    const NearestTouch* wall = meets(here, {end.x, here.y}, low) && counts(low) ? &low : nullptr;
    if (meets(higher, {end.x, higher.y}, high) && counts(high) && (!wall || far(high.m_touch.m_contact.m_at.x) < far(low.m_touch.m_contact.m_at.x))) wall = &high;
    if (wall) {
        const Touch& touch = wall->m_touch;
        const PolygonsShape* const shape = polygons_of(touch);
        const uint32_t number = touch.m_edge >> 16 & 0x7FFF, corner = touch.m_edge & 0xFFFF;
        if (!shape || number >= shape->m_polygons.size() || corner >= plane::edges_of(shape->m_polygons.begin()[number])) return {Wall::kTooMuch, 0, far(touch.m_contact.m_at.x)};
        const Polygon& polygon = shape->m_polygons.begin()[number];
        const plane::Edge edge = plane::edge_of(polygon, corner);
        if (is_steep(edge)) {
            const int32_t meters = meters_of(wall_height(polygon, corner, foot_of(own).y));
            return {meters ? Wall::kUp : Wall::kTooMuch, meters, far(edge.from.x)};
        }
    }

    NearestTouch ahead({end.x, end.y, 0}), below({end.x, end.y, 0});
    if (meets({end.x, end.y, 0}, {canonical(end.x + canonical(way.x * kAhead)), canonical(end.y + canonical(way.y * kAhead))}, ahead)) return {Wall::kTooMuch, 0, far(edge_at)};
    if (!meets({end.x, end.y, 0}, {end.x, canonical(end.y + kDeep)}, below) || !polygons_of(below.m_touch)) return found;
    const Vector2 down = plane::minus(plane::xy(below.m_touch.m_contact.m_at), end);
    if (const int32_t meters = meters_of(canonical(std::sqrt(canonical(plane::dot(down, down)))))) return {Wall::kDown, meters, far(edge_at)};
    return found;
}

}  // namespace

float CGammaAIComponent::free_way(float side) const {
    const auto* const moves = dynamic_cast<const CCharacterMovement*>(entity->way(Way::kMovement));
    const float half = moves ? moves->half_side() : 0, end = path_end(side < 0).value_or(0);
    const float path = std::fabs(canonical(canonical(side > 0 ? end + half : end - half) - entity->place.place().x)), wall = find_wall(*this, {side, 0, 0}).distance;
    return path >= wall ? wall : path;
}

CGammaAIComponent::Climb CGammaAIComponent::climb(const Vector3& way, float* off) {
    constexpr float kRight = 5.0f, kTurned = 1.5f;
    const auto is = [this](Climb what) { return m_climb = what; };
    if (!entity->way(Way::kAnimation)) return is(Climb::kNothing);
    const Vector3 angles = entity->place.angles(), looks = ahead(angles);
    const float toward = canonical(canonical(canonical(looks.x * way.x) + canonical(looks.y * way.y)) + canonical(looks.z * way.z));
    if (std::fabs(angles.y) <= kTurned || plane::whole(toward) <= kUpright) return is(Climb::kLooksAway);
    const Found found = find_wall(*this, way);
    if (found.wall == Wall::kNone) return is(Climb::kNothing);
    if (found.wall != Wall::kDown)
        if (const Climb into = climb_into_valve(off); into != Climb::kNothing) return is(into);
    const float from = found.wall == Wall::kDown ? settings().m_climbs_down_from : settings().m_climbs_up_from;
    *off = std::fabs(canonical(found.distance - from));
    const bool is_there = canonical(*off - kRight) <= 0 && 0 <= canonical(*off + kRight);
    if (is_there && found.wall == Wall::kTooMuch) return is(Climb::kAtWall);
    if (is_there) {
        const std::string name = std::string(m_is_frozen ? "frozen" : "") + (found.wall == Wall::kUp ? "climbup" : "climbdown") + std::to_string(found.meters) + "m";
        start_action(*entity, name.c_str());
        return is(Climb::kClimbs);
    }
    if (!(from >= found.distance)) return is(found.wall == Wall::kTooMuch ? Climb::kNotYetAtWall : Climb::kNotYet);
    return is(Climb::kTooNear);
}

}  // namespace msr::game
