#include "game/world/ai_path_following.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/nav_mesh.h"
#include "game/world/nav_search.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;
using plane::xy;

namespace {
CMovementComponent* movement_of(const CEntity& entity) { return dynamic_cast<CMovementComponent*>(entity.way(Way::kMovement)); }

float length(const Vector2& way) { return canonical(std::sqrt(plane::dot(way, way))); }
float length(const Vector3& way) { return canonical(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z)); }
bool is_none(float x, float by) { return plane::near(x, 0, by); }

// Of length 1, or none.
Vector2 direction(const Vector2& way) {
    const float its = length(way);
    return its == 0 ? way : plane::times(way, canonical(1.0f / its));
}

// The original goes along the path's first line, and has no other.
int32_t places_of(const LevelPath* path) { return path && !path->lines.empty() ? int32_t(path->lines[0].size()) : 0; }

// How fast it moved, as a share of its speed.
float share_of_speed(const CMovementComponent* movement) {
    if (!movement || !(movement->real_speed_length > 0)) return 0;
    const float speed = movement->CMovementComponent::motion_speed();
    return speed > 0 ? canonical(movement->real_speed_length / speed) : 0;
}

// The one that it looks to.
Vector2 side_of(CEntity& entity) { return {entity.place.angles().y > 0 ? 1.0f : -1.0f, 0}; }

template <class T>
void take_one(std::optional<T>& kept, const std::optional<T>& given, bool all) {
    if (all || given) kept = given;
}
}  // namespace

const Vector3* FollowingMode::place_of(int32_t number) const {
    if (number < 0) {
        const auto count = int32_t(m_way_to_path.size());
        return number + count > 0 ? &m_way_to_path[size_t(number + count)] : nullptr;
    }
    const LevelPath* const path = m_follow.path.value_or(nullptr);
    return number < places_of(path) ? &path->lines[0][size_t(number)] : nullptr;
}

bool FollowingMode::is_narrow(int32_t number) const {
    const LevelPath* const path = m_follow.path.value_or(nullptr);
    if (number >= 0) return path && size_t(number) < path->narrow.size() && path->narrow[size_t(number)];
    const int64_t at = number + int64_t(m_narrow_to_path.size());
    return at >= 0 && m_narrow_to_path[size_t(at)];
}

const Vector3* FollowingMode::following(int32_t place, int32_t way, int32_t* number) const {
    const auto its = [&](int32_t which) {
        if (number) *number = which;
        return place_of(which);
    };
    const int32_t count = places_of(m_follow.path.value_or(nullptr));
    int32_t next = place + way;
    if (place < 0) {
        next = place + 1;
        if (const Vector3* const there = next < 0 ? its(next) : nullptr) return there;
        if (next == 0) next = m_first;
    }
    if (count > 0 && (next < 0 || next >= count)) {
        if (m_follow.type == PathOrder::Type::kPingPong) return its(place - way);
        if (m_follow.type == PathOrder::Type::kLoop) return its(way > 0 ? 0 : count - 1);
        return nullptr;
    }
    return its(next);
}

bool FollowingMode::goes_to_last() const {
    constexpr float kHardly = 0x1p-23f;
    const LevelPath* const path = m_follow.path.value_or(nullptr);
    const Vector3* const its = places_of(path) > 0 ? place_of(m_at) : nullptr;
    if (!its) return false;
    const Vector3& last = path->lines[0].back();
    const auto differ = [](float a, float b) { return kHardly <= std::fabs(canonical(a - b)); };
    return !differ(its->x, last.x) && !differ(its->y, last.y) && !differ(its->z, last.z);
}

// FIX (A): the original never ends on a path without an end whose places are all one.
bool FollowingMode::turns_round_within(float far) const {
    if (!places_of(m_follow.path.value_or(nullptr))) return false;
    const auto minus = [](const Vector3& a, const Vector3& b) { return Vector3{canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; };
    const auto goes_left = [](const Vector3& from, const Vector3& to) { return 0 <= canonical(from.x - to.x); };
    int32_t at = m_at;
    const Vector3* next = place_of(at);
    if (!next) return false;                         // FIX (A): the original reads through null
    const Vector3 here = m_entity->place.place();
    const bool begins_left = goes_left(here, *next);
    Vector3 from = here;
    float gone = 0;
    for (int32_t idle = 0; next && !(far < gone) && idle <= places_of(*m_follow.path);) {
        Vector3 to = *next;
        const Vector3 way = minus(to, from);
        const float part = canonical(std::sqrt(canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z))));
        idle = part > 0 ? 0 : idle + 1;
        gone = canonical(gone + part);
        if (far < gone) {                            // only as much of it as is that near
            const float one = canonical(1.0f / part), much = canonical(part - canonical(gone - far));
            const auto along = [&](float begin, float its) { return canonical(begin + canonical(canonical(its * one) * much)); };
            to = {along(from.x, way.x), along(from.y, way.y), along(from.z, way.z)};
        }
        if (goes_left(from, to) != begins_left) return true;
        from = to;
        next = following(at, m_way, &at);
    }
    return false;
}

bool FollowingMode::has_room_along(const LevelPath& path, float far) const {
    constexpr float kNear = 100.0f;
    FollowingMode there = *this;
    there.m_follow.path = &path;
    there.m_follow.begins_toward.reset();
    there.m_at = there.nearest();
    const Vector3* const at = there.place_of(there.m_at);
    if (!at || !(std::fabs(canonical(at->y - m_entity->place.place().y)) < kNear)) return false;
    there.m_way = there.way_toward(there.m_at, side_of(*m_entity));
    return !there.turns_round_within(far);
}

// The nearest of those on the side that it looks to, or that the order says; if it looks to neither, the nearest on the side whose nearest is farther.
int32_t FollowingMode::nearest() const {
    const LevelPath* const path = *m_follow.path;
    const Vector3 at = m_entity->place.place();
    const Vector3 here{canonical(at.x + m_offset.x), canonical(at.y + m_offset.y), canonical(at.z + m_offset.z)};
    int32_t left = kNowhere, right = kNowhere;
    float left_away = 0x1.fffffep127f, right_away = left_away;
    for (int32_t i = 0; i < places_of(path); ++i) {
        const Vector3& place = *place_of(i);
        const Vector3 way{canonical(place.x - here.x), canonical(place.y - here.y), canonical(place.z - here.z)};
        const float away = way.x * way.x + way.y * way.y + way.z * way.z;
        if (place.x > here.x) {
            if (away < right_away) right_away = away, right = i;
        } else if (away < left_away) {
            left_away = away, left = i;
        }
    }
    const float angle = m_follow.begins_toward ? CMovementComponent::angles_along(*m_follow.begins_toward).y : m_entity->place.angles().y;
    int32_t its = right_away > left_away ? right : left;
    if (plane::whole(angle) > plane::kOne)
        its = right != kNowhere ? right : left;
    else if (std::bit_cast<uint32_t>(canonical(angle)) > 0xBF800000)   // below -1
        its = left != kNowhere ? left : right;
    return its == kNowhere ? 0 : its;
}

// The one of its two neighbors that lies more to the side it looks to.
int32_t FollowingMode::way_from(int32_t place) const {
    if (m_follow.type == PathOrder::Type::kOnce) return 1;
    return way_toward(place, m_follow.begins_toward ? xy(*m_follow.begins_toward) : side_of(*m_entity));
}

int32_t FollowingMode::way_toward(int32_t place, const Vector2& side) const {
    const Vector3 *const after = following(place, 1), *const before = following(place, -1);
    if (!after) return before ? -1 : 1;
    if (!before) return 1;
    const Vector2 from = xy(*place_of(place));
    const Vector2 to_after = direction(plane::minus(xy(*after), from)), to_before = direction(plane::minus(xy(*before), from));
    return plane::dot(side, to_before) < plane::dot(side, to_after) ? 1 : -1;
}

bool FollowingMode::go_to(int32_t place) {
    const Vector3* const its = place_of(place);
    if (!its) return false;
    m_to = xy(*its);
    m_way_there = plane::minus(m_to, xy(m_entity->place.place()));
    m_before = m_at;
    m_at = place;
    m_has_next = following(place, m_way) != nullptr;
    return true;
}

bool FollowingMode::is_there() const {
    const float at = m_follow.reached_at.value_or(m_its->m_reached_at);
    const Vector2 way = plane::minus(m_to, xy(m_entity->place.place()));
    return !(plane::dot(m_way_there, way) > 0) || canonical(at * at) > plane::dot(way, way);
}

bool FollowingMode::goes_on() {
    const int32_t count = places_of(m_follow.path.value_or(nullptr));
    int32_t next = m_at + m_way, its_way = m_way;
    if (m_at < 0) {
        next = m_at + 1 < 0 ? m_at + 1 : m_first;
    } else if (next < 0 || next >= count) {
        if (m_follow.type == PathOrder::Type::kPingPong)
            its_way = -m_way, next = m_at - m_way;
        else if (m_follow.type == PathOrder::Type::kLoop)
            next = m_way > 0 ? 0 : count - 1;
    }
    if (m_at >= 0) m_is_narrow = is_narrow(its_way >= 0 ? m_at : next);
    if (!go_to(next)) return false;
    m_way = its_way;
    return true;
}

// The point runs on along the path until it is as far from the creature as that looks ahead, or the path ends.
// FIX (A): the original never ends on a path without an end that stays nearer than that, or of one place; and reads through null when there is no next place.
void FollowingMode::go_ahead(const Vector2& here) {
    constexpr float kHardly = 0.1f;
    constexpr int kMost = 10000;
    const float ahead = m_follow.looks_ahead.value_or(m_its->m_looks_ahead);
    const auto to_go = [&] {
        const float its = canonical(ahead - length(plane::minus(here, m_ahead)));
        return 0 > its ? 0.0f : its;
    };
    float left = to_go();
    for (int rounds = 0; !is_none(left, kHardly) && rounds < kMost; ++rounds) {
        const Vector2 way = plane::minus(m_to, m_ahead);
        const float far = length(way);
        float moved = 0;
        if (!is_none(far, kHardly)) {
            moved = left < far ? left : far;
            m_ahead = plane::plus(m_ahead, plane::times(plane::times(way, canonical(1.0f / far)), moved));
        }
        left = canonical(left - moved);
        if (!is_none(left, kHardly)) {
            if (!m_has_next) break;
            if (!goes_on()) break;
        } else if (m_has_next) {
            left = to_go();
        }
    }
    m_way_there = plane::minus(m_to, xy(m_entity->place.place()));
}

// An action that let it go moves where it looks from (m_offset): the way still begins where it is, and goes toward there first.
// FIX (A): in a level without a file of its polygons the original reads through null; here there is no way then.
bool FollowingMode::find_way_there(const Vector2& from) {
    const auto* const movement = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    const float half = movement ? movement->half_side() : 0;
    const Vector2 far = plane::minus(from, m_to);
    if (!(plane::dot(far, far) > half) || !g_nav_mesh) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    std::vector<bool> narrow;
    const std::vector<Vector2> found = find_way(*g_nav_mesh, canonical(half + m_follow.radius_offset.value_or(0.0f)), from, m_to, ai && ai->own() && ai->own()->m_through_blocks, &narrow);
    if (found.empty()) return false;
    constexpr float kHardly = 0.001f;
    m_way_to_path.clear();
    const bool aside = !is_none(m_offset.x, kHardly) || !is_none(m_offset.y, kHardly) || !is_none(m_offset.z, kHardly);
    if (aside) m_way_to_path.push_back(m_entity->place.place()), narrow.insert(narrow.begin(), false);
    m_narrow_to_path = std::move(narrow);
    for (const Vector2& each : found) m_way_to_path.push_back(plane::flat(each));
    if (aside) m_way_to_path[1] = plane::flat(plane::plus(xy(m_way_to_path[0]), plane::times(xy(m_offset), m_its->m_way_begins)));
    return true;
}

void FollowingMode::find_path(const LevelPath* path) {
    if (!path) return;
    const bool was_on_it = m_at != kNowhere;
    const Vector2 before = m_ahead;
    m_has_next = false;
    const Vector2 here = xy(m_entity->place.place()), from = plane::plus(here, xy(m_offset));
    m_ahead = from;
    const int32_t first = nearest();
    m_way = way_from(first);
    if (!go_to(first)) return;
    if (find_way_there(from)) {
        m_first = first;
        m_has_next = false;
        if (!go_to(1 - int32_t(m_way_to_path.size()))) return;
    }
    if (was_on_it) m_ahead = before;
    go_ahead(here);
    m_place = plane::flat(m_ahead);
    m_is_narrow = false;
}

void FollowingMode::begins(Kind) {
    m_share = share_of_speed(movement_of(*m_entity));
    find_path(m_follow.path.value_or(nullptr));
}

void FollowingMode::ends(Kind) {
    m_at = m_first = kNowhere;
    m_way = 0;
    m_has_next = false;
    m_way_to_path.clear();
    m_to = m_way_there = {0, 0};
    if (CMovementComponent* const movement = movement_of(*m_entity)) movement->through_all = false;
}

void FollowingMode::take(const NavigationOrder& order, bool all) {
    NavigationMode::take(order, all);
    if (order.kind != Kind::kFollowPath && order.kind != Kind::kSteer) return;
    take_one(m_wanted, order.how_much, all);
    const PathOrder& its = order.follow;
    take_one(m_follow.path, its.path, all);
    take_one(m_follow.type, its.type, all);
    take_one(m_follow.reached_at, its.reached_at, all);
    take_one(m_follow.looks_ahead, its.looks_ahead, all);
    take_one(m_follow.change_a_second, its.change_a_second, all);
    take_one(m_follow.looks_up, its.looks_up, all);
    take_one(m_follow.full_look_up_at, its.full_look_up_at, all);
    take_one(m_follow.most_look_up, its.most_look_up, all);
    take_one(m_follow.begins_toward, its.begins_toward, all);
    take_one(m_follow.ignores_collision, its.ignores_collision, all);
    take_one(m_follow.radius_offset, its.radius_offset, all);
    take_one(m_follow.looks_to_path, its.looks_to_path, all);
    if (!its.path.value_or(nullptr)) return;
    m_at = m_before = m_first = kNowhere;
    m_way_to_path.clear();
    const CAINavigationComponent* const navigation = m_entity->way(Way::kAI) ? navigation_of(*m_entity) : nullptr;
    if (navigation && navigation->mode() == this) find_path(*m_follow.path);
}

// It goes on as fast as its action took it, and looks for the path that way.
void FollowingMode::released(const Vector3& speed) {
    constexpr float kHardly = 0.001f;
    const CMovementComponent* const movement = movement_of(*m_entity);
    const bool moved = !is_none(speed.x, kHardly) || !is_none(speed.y, kHardly) || !is_none(speed.z, kHardly);
    const float its = moved ? length(speed) : 0.0f;
    if (movement && its > 0) {
        m_share = canonical(its / movement->CMovementComponent::motion_speed());
        const float by = canonical(1.0f / canonical(length(speed) + 0.0001f)), ahead = m_follow.looks_ahead.value_or(m_its->m_looks_ahead);
        const auto part = [&](float each) { return canonical(canonical(canonical(each * by) * ahead) * m_its->m_looks_after_action); };
        m_offset = {part(speed.x), part(speed.y), part(speed.z)};
        auto* const ai = dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI));
        if (ai && plane::whole(m_share) > plane::kOne) ai->m8C8 = true, ai->m8CC = -1.0f;
    } else {
        m_share = share_of_speed(movement);
    }
    m_at = m_before = m_first = kNowhere;
    m_way_to_path.clear();
    find_path(m_follow.path.value_or(nullptr));
    m_offset = {0, 0, 0};
}

void FollowingMode::look_up(const Vector2& here) {
    using LooksUp = CCharClassAINavigationComponent::LooksUp;
    const LooksUp how = m_follow.looks_up.value_or(m_its->m_looks_up);
    if (how == LooksUp::kNever) return;
    float up = canonical(m_ahead.y - here.y);
    if (how == LooksUp::kTheOtherWay) up = -up;
    if (how == LooksUp::kUp) up = std::fabs(up);
    if (how == LooksUp::kDown) up = -std::fabs(up);
    const float full = m_follow.full_look_up_at.value_or(m_its->m_full_look_up_at);
    if (up <= -full)
        up = -full;
    else if (up >= full)
        up = full;
    m_look.y = canonical(canonical(up / full) * m_follow.most_look_up.value_or(m_its->m_most_look_up));
    const float by = canonical(1.0f / canonical(length(m_look) + 0.0001f));
    m_look = {canonical(m_look.x * by), canonical(m_look.y * by), canonical(m_look.z * by)};
}

// It is between two places, and less than 20 from the line through them. FIX (A): without a path the original reads through null.
bool FollowingMode::keeps_to_line() const {
    const Vector3* const from = place_of(m_before);
    if (!from || m_at < 0) return false;
    const Vector2 here = xy(m_entity->place.place()), along = plane::minus(xy(*from), m_to);
    const Vector2 its = plane::times(along, canonical(1.0f / canonical(length(along) + 0.0001f)));
    const float past = canonical(its.y * from->y + canonical(its.x * from->x - plane::dot(here, its)));
    const Vector2 off = plane::minus(here, plane::plus(xy(*from), plane::times(its, -past)));
    return plane::whole(plane::dot(off, off)) < 0x43C80000;   // 400
}

void FollowingMode::forget_order() {
    is_there_now();
    m_wanted.reset();
    m_follow = {};
}

void FollowingMode::step(float delta) {
    NavigationMode::step(delta);
    if (!m_follow.path.value_or(nullptr) || action_has(*m_entity, "Ignore Follow Path")) {
        m_place = m_entity->place.place();
    } else {
        if (!m_has_next && is_there()) {
            m_share = 0;
            forget_order();                          // and then it stays where it is
        } else {
            if (m_wanted) come_to(*m_wanted, delta);
            const Vector2 here = xy(m_entity->place.place());
            go_ahead(here);
            m_place = plane::flat(m_ahead);
            const Vector3* const first = m_at < 0 && m_follow.looks_to_path.value_or(true) ? place_of(m_first) : nullptr;
            m_look = {(first ? first->x : m_ahead.x) > here.x ? 1.0f : -1.0f, 0, 0};
            look_up(here);
        }
    }
    if (CMovementComponent* const movement = movement_of(*m_entity)) movement->through_all = m_follow.ignores_collision.value_or(false) && keeps_to_line();
}

// Little by little, unless its action says otherwise; four times as fast while it is after its target. FIX (A): without an animation the original reads through null.
void FollowingMode::come_to(float wanted, float delta) {
    if (!plane::near(m_share, wanted, 0.001f)) {
        if (!action_has(*m_entity, "Ignore Follow Path Speed Interpolation")) {
            float change = m_follow.change_a_second.value_or(1.0f);
            const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
            if (ai && ai->m8C8) change = canonical(change * 4.0f);
            const bool slower = m_share > wanted;
            m_share = canonical(m_share + canonical(canonical((slower ? -1.0f : 1.0f) * delta) * change));
            if (slower ? wanted < m_share : !(m_share > wanted)) wanted = m_share;
        }
        m_share = wanted;
    }
    m_how_much = m_share;
}

}  // namespace msr::game
