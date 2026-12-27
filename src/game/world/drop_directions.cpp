// Which way drops may leave. docs/drops.md, "Where to".
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/math/vector2.h"
#include "game/world/door_shield_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/flying_drops.h"

namespace msr::game {

using crt::canonical;

namespace {

float along(const Vector2& way, const Vector2& other) { return canonical(canonical(way.x * other.x) + canonical(way.y * other.y)); }
Vector2 back(const Vector2& of) { return {-of.x, -of.y}; }

// Into the ground that it walks on or that it touched last. False without one, or if its settings let drops go there.
bool way_into_ground(const CEntity& from, Vector2& to) {
    const CDropComponent* const part = drop_of(from);
    const auto* const settings = part ? static_cast<const CCharClassDropComponent*>(part->settings) : nullptr;
    const auto* const moves = static_cast<const CEnemyMovement*>(from.way(Way::kEnemyMovement));
    if (!settings || !settings->m_not_into_ground || !moves) return false;
    if (moves->its->along_ground) {
        to = back(moves->walk.m_normal);
        return true;
    }
    const Touch& last = moves->kept_touch;
    if (!last.m_collider || !(last.m_contact.m_says & Contact::kToward)) return false;
    to = {last.m_contact.m_toward.x, last.m_contact.m_toward.y};
    return true;
}

// That side as the creature stands. A door's shield looks along another axis. None for the player's, so that with it every direction is shut.
Vector2 way_of_side(const CEntity& from, DropSide side) {
    if (side < DropSide::kFront || side > DropSide::kBackDown) return {0, 0};
    ObjectPlace its = from.place;
    const Matrix& stands = its.matrix();
    const auto axis = [&stands](size_t which) { return Vector2{stands.rows[0][which], stands.rows[1][which]}; };
    const Vector2 up = axis(1);
    if (side == DropSide::kUp) return up;
    if (side == DropSide::kDown) return back(up);
    const bool is_shield = dynamic_cast<const CDoorShieldLifeComponent*>(from.way(Way::kLife));
    const Vector2 front = is_shield ? back(axis(0)) : axis(2);
    const bool to_back = side == DropSide::kBack || side == DropSide::kBackUp || side == DropSide::kBackDown;
    Vector2 way = to_back ? back(front) : front;
    if (side == DropSide::kFront || side == DropSide::kBack) return way;
    const bool upward = side == DropSide::kFrontUp || side == DropSide::kBackUp;
    way = upward ? Vector2{canonical(way.x + up.x), canonical(way.y + up.y)} : Vector2{canonical(way.x - up.x), canonical(way.y - up.y)};
    const float length = canonical(std::sqrt(along(way, way)));
    return length == 0 ? way : Vector2{canonical(way.x / length), canonical(way.y / length)};
}

}  // namespace

DropDirections open_directions(const CEntity& from, const Drops& how) {
    constexpr float kEighth = 0x1.921fb6p-1f;            // of a turn; there 0x00748590
    constexpr float kIntoGround = 0.7f, kNearSide = 0.1f, kOnlySide = 0.8f;
    DropDirections to;
    Vector2 down{0, 0};
    const bool ground_counts = way_into_ground(from, down), side_counts = how.m_side != DropSide::kNone;
    if (!ground_counts && !side_counts) return to;
    const Vector2 side = way_of_side(from, how.m_side);
    const float least = how.m_only_that_side ? kOnlySide : kNearSide;
    for (uint32_t i = 0; i < to.m_used.size(); ++i) {
        const float angle = canonical(kEighth * static_cast<float>(i));
        const Vector2 way{crt::f32_cos(angle), crt::f32_sin(angle)};
        const bool in_ground = ground_counts && std::bit_cast<int32_t>(along(down, way)) > std::bit_cast<int32_t>(kIntoGround);
        if (in_ground || (side_counts && !crt::ge_or_nan(along(side, way), least))) to.m_used[i] = DropDirections::kShut;
    }
    return to;
}

}  // namespace msr::game
