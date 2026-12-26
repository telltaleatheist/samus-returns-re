// What her free aim goes to by itself when she fires. docs/movement.md, "What is near her aim".
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/math/angles.h"
#include "game/world/actor_actions.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kTurn = 0x1.921fb6p+2f;
constexpr uint32_t kLooksFor = kHittableEnemy | kHittableEnemyNoAutoaim;

Vector2 flat(const Vector3& v) { return {v.x, v.y}; }
Line line(const Vector3& from, const Vector3& to) { return {flat(from), flat(to), {canonical(to.x - from.x), canonical(to.y - from.y)}}; }
Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 apart(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }

// From one to the other on the screen's plane, one long, or as it is without a length.
Vector2 way_to(const Vector3& from, const Vector3& to) {
    const Vector2 way{canonical(to.x - from.x), canonical(to.y - from.y)};
    const float length = canonical(std::sqrt(canonical(canonical(way.x * way.x) + canonical(way.y * way.y))));
    return length == 0 ? way : Vector2{canonical(way.x / length), canonical(way.y / length)};
}

// Where an angle from the side that she faces points to. @ 0x00246584
Vector3 way_of(float angle, bool left) {
    const Vector2 way = left ? turned({-1, 0}, -angle) : turned({1, 0}, angle);
    return {way.x, way.y, 0};
}

// To her left as she would walk along it, for one who looks at the screen: the way times 0, 0, -1.
Vector3 beside(const Vector3& way) {
    const auto part = [](float a, float b, float c, float d) { return canonical(canonical(a * b) - canonical(c * d)); };
    return {part(0, way.z, -1, way.y), part(-1, way.x, 0, way.z), part(0, way.y, 0, way.x)};
}

// Whose the touched collider is, or null. One that isn't to be aimed at counts as nobody's when `aims`.
CEntity* struck(const Touch& touch, bool aims) {
    const Collider* const its = touch.m_collider.get();
    if (!its || its->m_whose != Whose::kEntitys || !its->m_part || (aims && its->m_layers & kHittableEnemyNoAutoaim)) return nullptr;
    return its->m_part->entity;
}

}  // namespace

void CAimComponent::place_cone(float angle, AutoAim& it) const {
    static const StringId kMuzzle("DC_Shot");
    const Vector3 way = way_of(angle, entity->place.angles().y < 0), side = beside(way);
    it.from = entity->place.place();
    if (const auto* const its = dynamic_cast<const CAnimationComponent*>(entity->way(Way::kAnimation))) {
        const AnimationTree::Named* const top = its->m_tree ? its->m_tree->named(StringId("Top")) : nullptr;
        const Action* const now = top && !top->nodes.empty() ? top->nodes[0]->m_playing.m28 : nullptr;
        Matrix joint = scale_matrix(1, 1, 1);
        its->joint_in(canonical(canonical((now ? now->seconds : 0) * angle) * 0x1.45f306p-3f), now, kMuzzle, &joint);
        it.from = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
    }
    const Vector3 ahead = scaled(way, m_auto_aim_cone_length);
    it.edges[0] = sum(sum(it.from, scaled({-side.x, -side.y, -side.z}, m_auto_aim_width)), ahead);
    it.edges[1] = sum(sum(it.from, scaled(side, m_auto_aim_width)), ahead);
}

// FIX (A): a contact whose collider is gone is passed over. The original reads through null.
void CAimComponent::find_near(float angle, AutoAim& it, bool fires) const {
    const Vector3 side = beside(way_of(angle, entity->place.angles().y < 0));
    it.target_at = {0, 0, 0};
    it.who = {};
    if (!g_level_shapes) return;
    Space& space = g_level_shapes->m_space;
    const Vector3 along = scaled(it.way, settings_of_it().auto_aim_length);

    // She aims at one already: that is no target, and she turns to none. The laser takes that one like any other.
    NearestTouch straight(it.from);
    if (fires && space.test_line(kLooksFor, line(it.from, sum(it.from, along)), &straight))
        if (const CEntity* const who = struck(straight.m_touch, true); who && who->way(Way::kAI)) {
            it.target_at = straight.m_touch.m_contact.m_at;
            return;
        }

    SegmentShape across;
    const Vector3 half = scaled(side, m_auto_aim_width);
    across.m_from = flat(apart(it.from, half)), across.m_to = flat(sum(it.from, half));
    NearestTouches near(it.from);
    if (!space.test_way(kLooksFor, across, place_and_scale({0, 0, 0}, {1, 1, 1}), flat(along), &near)) return;
    for (uint32_t i = 0; i < near.m_count; ++i) {
        const Touch& touch = near.m_touches[i];
        CEntity* const who = struck(touch, true);
        if (!who || !stands_on_screen(*who)) continue;
        const Vector2 to = way_to(it.from, touch.m_contact.m_at), low = way_to(it.from, it.edges[0]), high = way_to(it.from, it.edges[1]);
        const auto over = [](float a, float b, float c, float d) { return canonical(canonical(a * b) + canonical(c * d)); };
        const float past_low = over(-low.y, to.x, low.x, to.y), past_high = over(high.y, to.x, -high.x, to.y);
        if (!(past_low <= 0 && past_high <= 0)) {    // outside: only if that edge meets it first
            NearestTouch at_edge(it.from);
            if (!space.test_line(kLooksFor, line(it.from, it.edges[past_low > 0 ? 0 : 1]), &at_edge) || struck(at_edge.m_touch, false) != who) continue;
        }
        it.target_at = touch.m_contact.m_at;
        it.who = EntityHandle(who);
        return;
    }
}

// Once the stick moves, what she had turned by itself goes again, by as much as the stick moves; by half of that when it moves toward where she aims.
void CAimComponent::let_go_of_near(float angle, AutoAim& it) const {
    const float whole_angle = angle < 0 ? canonical(angle + kTurn) : angle;
    constexpr float kSame = 0x1.0624dep-10f;         // 0.001
    if (!crt::gt_or_nan(canonical(whole_angle - kSame), it.asked) && canonical(whole_angle + kSame) >= it.asked) return;
    const float off = it.off;
    if (!crt::gt_or_nan(canonical(off - kSame), 0) && canonical(off + kSame) >= 0) return;
    float by = canonical(std::abs(canonical(angle - it.asked)));
    if ((it.asked > angle && off < 0) || (it.asked < angle && off > 0)) by = canonical(by * 0.5f);
    if (off > 0) {
        const float now = canonical(off - by);
        it.off = now > 0 ? now : 0;
    } else if (off < 0) {
        const float now = canonical(off + by);
        it.off = crt::le_or_nan(now, 0) ? now : 0;
    }
}

// Where the stick points, from the side she faces; false, and ahead, while it is less than a third of the way out.
bool CAimComponent::stick_angle(float across, float up, AutoAim& it, float* angle) const {
    const float squared = canonical(canonical(across * across) + canonical(up * up));
    *angle = 0;
    if (plane::whole(squared) < 0x3DDF06F8) return false;
    const float by = canonical(1.0f / canonical(std::sqrt(squared) + 0x1.a36e2ep-14f));
    it.way = {canonical(across * by), canonical(up * by), canonical(0 * by)};
    *angle = crt::f32_acos(m_side >= 0 ? it.way.x : -it.way.x);
    if (it.way.y < 0) *angle = canonical(kTurn - *angle);
    return true;
}

float CAimComponent::asked_angle(AutoAim& it, bool fires) const {
    float angle;
    const bool points = stick_angle(fires ? m_free_x : m_smooth_x, fires ? m_free_y : m_smooth_y, it, &angle);
    if (!points) {
        it.way = {0, 0, 0};
        it.off = it.off_to = 0;
    }
    if (!points || !fires) {
        let_go_of_near(angle, it);
    } else {
        angle = out_of_closed(angle);
        if (m_auto_aim) {
            place_cone(angle, it);
            find_near(angle, it, true);
            it.off_to = off_to_target(it, angle);
            turn_off(it, -1.0f, settings_of_it().auto_aim_interp);
        } else {
            it.off = 0;
        }
    }
    return it.asked = out_of_closed(canonical(it.off + angle));
}

// The original asks for an angle as well, by "m_fAutoAimInterp", and drops it.
bool CAimComponent::has_one_near() const {
    AutoAim it;
    float angle;
    if (stick_angle(m_smooth_x, m_smooth_y, it, &angle)) {
        if (!m_auto_aim) return false;
        angle = out_of_closed(angle);
        place_cone(angle, it);
        find_near(angle, it, false);
        return it.who.get() != nullptr;
    }
    if (!g_level_shapes) return false;
    place_cone(0, it);
    const float ahead = settings_of_it().auto_aim_length;
    NearestTouch straight(it.from);
    if (!g_level_shapes->m_space.test_line(kLooksFor, line(it.from, sum(it.from, {entity->place.angles().y > 0 ? ahead : -ahead, 0, 0})), &straight)) return false;
    const CEntity* const who = struck(straight.m_touch, true);
    return who && who->way(Way::kAI);
}

}  // namespace msr::game
