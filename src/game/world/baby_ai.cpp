#include "game/world/baby_ai.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/scene.h"
#include "game/graphics/screen_point.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/baby_movement.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/model_joint.h"
#include "game/world/nav_mesh.h"
#include "game/world/nav_search.h"
#include "game/world/smart_object.h"

namespace msr::game {

using crt::canonical;
using plane::xy;

constinit CClass CCharClassBabyHatchlingAIComponent::s_class = a_class<CCharClassBabyHatchlingAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassBabyHatchlingAIComponent");
constinit CClass CBabyHatchlingAIComponent::s_class = a_class<CBabyHatchlingAIComponent, CBehaviorTreeAIComponent>("CBabyHatchlingAIComponent");

namespace {

constexpr float kDepthSpeed = 210.0f;                // each second

CEntity* who_plays() { return game_entities().m_player.get(); }

bool plays(const CEntity& her, const char* part) {
    const CAnimationComponent* const its = animation_of(her);
    return its && its->m_tree && its->m_tree->plays(part, false);
}

float length(const Vector2& way) { return canonical(std::sqrt(plane::dot(way, way))); }

const Bounds2& bounds_of(Collider& its) {
    if (its.m_bounds_are_old) its.find_bounds();
    return its.m_bounds;
}

// The one that she stands at: what her movement touched last has a part for being used. Null without one.
const CSmartObjectComponent* smart_object_at(const CEntity& her) {
    static const StringId kSmartObject("SMARTOBJECT");
    const auto* const movement = dynamic_cast<const CMovementComponent*>(her.way(Way::kPlayerMovement));
    const Collider* const touched = movement ? movement->kept_touch.m_collider.get() : nullptr;
    const CEntity* const whose = touched && touched->m_part ? touched->m_part->entity : nullptr;
    return whose ? dynamic_cast<const CSmartObjectComponent*>(whose->part(kSmartObject)) : nullptr;
}

// A box, as the picture has it, in points.
struct Seen {
    int32_t left, right, least, most;
    bool all() const { return left >= 0 && right <= 400 && least >= 0 && most <= 240; }
    bool none() const { return right < 0 || left > 400 || most < 0 || least > 240; }
};
Seen seen(const Vector3& least, const Vector3& most) {
    ScreenPoint from, to;                            // FIX (A): what can't be found is at 0, where the original takes what the memory held
    find_on_screen(least, kPassWorld, from);
    find_on_screen(most, kPassWorld, to);
    return {from.x, to.x, std::min(from.y, to.y), std::max(from.y, to.y)};
}
Seen seen(const Vector3& at, float half) { return seen({canonical(at.x - half), canonical(at.y - half), at.z}, {canonical(at.x + half), canonical(at.y + half), at.z}); }

bool is_held(const CEntity* who) {
    const auto* const holds = who ? static_cast<const CGrabComponent*>(who->way(Way::kGrab)) : nullptr;
    return holds && holds->is_in_grab();
}

float length_of(const std::vector<Vector3>& line) {
    float all = 0;
    for (size_t i = 1; i < line.size(); ++i) {
        const float x = canonical(line[i].x - line[i - 1].x), y = canonical(line[i].y - line[i - 1].y), z = canonical(line[i].z - line[i - 1].z);
        all = canonical(canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))) + all);
    }
    return all;
}

}  // namespace

void CCharClassBabyHatchlingAIComponent::declare(Declare<CCharClassBabyHatchlingAIComponent>& d) {
    using C = CCharClassBabyHatchlingAIComponent;
    d.field<&C::m_beside>("m_fTargetOffsetX", 100.0f);
    d.field<&C::m_over>("m_fTargetOffsetY", 50.0f);
}

void CCharClassBabyHatchlingAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_sleeps_out_of_view = false;
}

void CBabyHatchlingAIComponent::declare(Declare<CBabyHatchlingAIComponent>& d) {
    using C = CBabyHatchlingAIComponent;
    d.field<&C::m_flies_about>("m_bApplyFlyEffect", false);
    d.field<&C::m_fly_period>("m_fFlyPeriod", 7.0f);
    d.field<&C::m_fly_width>("m_fFlyWidth", 30.0f);
    d.field<&C::m_fly_height>("m_fFlyHeight", 0.0f);
    d.property<&C::m_to_goal>("m_bTeleportOnNextUpdate", false);
}

CBabyHatchlingAIComponent* baby_ai_of(const CEntity* entity) { return entity ? dynamic_cast<CBabyHatchlingAIComponent*>(entity->way(Way::kAI)) : nullptr; }

void CBabyHatchlingAIComponent::take_settings(CCharClassComponent* given, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(given, its_own);
    m_its = dynamic_cast<const CCharClassBabyHatchlingAIComponent*>(given);
}

void CBabyHatchlingAIComponent::entered(ScenarioEntities&) {
    if (m_states) m_states->begin_again();
    m_to_goal = true;
    take_values_of_tree();
}

void CBabyHatchlingAIComponent::step(float delta) {
    constexpr float kDriftUnseen = 0.75f, kDrift = 0.5f;
    if (m_to_goal) {
        m_to_goal = false;
        put_at_goal();
    }
    CBehaviorTreeAIComponent::step(delta);
    m_she_uses = she_uses_something();
    if (!m_keeps_block) find_block();
    m_block_for = m_block ? canonical(m_block_for + delta) : 0.0f;
    find_goal(delta);
    entity->drift_factor = entity->is_out_of_view() ? kDriftUnseen : kDrift;
}

void CBabyHatchlingAIComponent::find_goal_at_once() {
    const bool smooths = m_smooths;
    m_smooths = false;
    m_she_uses = she_uses_something();
    find_goal(0);
    m_smooths = smooths;
}

void CBabyHatchlingAIComponent::put_at_goal() {
    find_goal_at_once();
    Vector3 there = plane::flat(m_goal);
    if (CBabyHatchlingMovement* const movement = baby_movement_of(*entity)) there.z = movement->m_depth = movement->m_depth_to;
    find_goal_at_once();
    entity->put_at(there);
}

bool CBabyHatchlingAIComponent::jump_out_of_view() {
    if (!m_has_goal || !own() || !g_nav_mesh) return false;   // FIX (A): without the level's polygons the original reads through null
    const Vector3 here = entity->place.place();
    const CBabyHatchlingMovement* const movement = baby_movement_of(*entity);
    const float half = movement ? movement->half_side() : 0;
    const std::vector<Vector2> way = find_way(*g_nav_mesh, half, xy(here), m_goal, own()->m_through_blocks);
    if (way.empty() || seen(here, half).all()) return false;
    const auto last = std::ranges::find_if(way.rbegin(), way.rend(), [half](const Vector2& each) { return seen(plane::flat(each), half).none(); });
    if (last == way.rend()) return false;
    find_goal_at_once();
    entity->put_at(plane::flat(*last));
    return true;
}

// FIX (A): without the level's blocks or polygons the original reads through null.
void CBabyHatchlingAIComponent::find_block() {
    constexpr float kSize = 100.0f, kHalf = 43.0f;   // of a block, and of the Baby
    m_block = nullptr;
    if (m_she_uses || stands_at_smart_object() || is_held(who_plays()) || !own() || !g_level_blocks || !g_nav_mesh) return;
    const Vector2 here = xy(entity->place.place());
    if (g_nav_mesh->polygon_at(here, own()->m_through_blocks) == NavMesh::kNowhere) return;
    float shortest = std::numeric_limits<float>::max();
    for (const auto& group : g_level_blocks->m_groups) {
        if (!group->m_on) continue;
        const Vector3 &least = group->m_origin, most{canonical(least.x + canonical(float(group->m_columns) * kSize)), canonical(least.y + canonical(float(group->m_rows) * kSize)), least.z};
        if (seen(least, most).none()) continue;
        for (Block& block : group->m_blocks) {
            if (block.m_kind != BlockKind::kBaby || block.m_state == BlockState::kBroken) continue;
            const Vector3 corner{block.m_at.x, block.m_at.y, least.z};
            if (!seen(corner, {canonical(corner.x + kSize), canonical(corner.y + kSize), corner.z}).all()) continue;
            const auto look = [&](FoundWay& out) { return find_way(*g_nav_mesh, kHalf, here, middle_of(block), own()->m_through_blocks, out); };
            FoundWay way;
            if (!look(way)) continue;
            const Bounds3 around = way.bounds(0);
            if (!seen({canonical(around.least.x - kHalf), canonical(around.least.y - kHalf), around.least.z}, {canonical(around.most.x + kHalf), canonical(around.most.y + kHalf), around.most.z}).all()) continue;
            const float far = length_of(way.lines[0]);
            if (!(far < shortest)) continue;
            shortest = far;
            m_block = &block;
            look(m_block_way);
        }
    }
}

bool CBabyHatchlingAIComponent::stands_at_smart_object() {
    const CEntity* const her = who_plays();
    return her && smart_object_at(*her);
}

// FIX (A): nobody plays, here and where a goal is looked for: the original reads through null.
bool CBabyHatchlingAIComponent::she_uses_something() const {
    static const StringId kUses[] = {StringId("usecharge"), StringId("usechargeinit"), StringId("usechargeend"), StringId("useplatform"), StringId("useplatformend"),
                                     StringId("useplatforminit"), StringId("useteleporterend"), StringId("useteleporterinit"), StringId("useelevator")};
    const CEntity* const her = who_plays();
    if (!her) return false;
    return std::ranges::any_of(kUses, [her](const StringId& each) { return action_goes_on(*her, each); }) || plays(*her, "useinit");
}

void CBabyHatchlingAIComponent::depth_to(float z) const {
    if (CBabyHatchlingMovement* const movement = baby_movement_of(*entity)) movement->m_depth_to = z, movement->m_depth_speed = kDepthSpeed;
}

// One that isn't found is still taken, where it was looked for last.
void CBabyHatchlingAIComponent::find_goal(float delta) {
    constexpr float kTurn = 0x1.921fb6p+2f;
    Vector2 wanted = m_goal;
    m_has_goal = false;
    CEntity* const her = who_plays();
    if (CComponent* const movement = her ? her->way(Way::kPlayerMovement) : nullptr)
        m_has_goal = dynamic_cast<CMorphBallMovement*>(movement) ? goal_by_ball(*her, wanted) : goal_by_standing(*her, wanted);
    if (m_flies_about) {
        const float angle = canonical(canonical((g_game ? g_game->m_time_played : 0.0f) * kTurn) / m_fly_period);
        wanted.x = canonical(wanted.x + m_fly_width * crt::f32_sin(angle));
        wanted.y = canonical(wanted.y + m_fly_height * crt::f32_sin(canonical(angle * 2.0f)));
    }
    if (m_smooths) wanted = go_on(delta, wanted);
    m_goal_moved = plane::minus(wanted, m_goal);
    m_goal = wanted;
}

// No farther behind her than that, and through no wall: it passes over what lies in between at once.
// FIX (A): in no time, or without the level's polygons, the original goes on for ever or reads through null.
Vector2 CBabyHatchlingAIComponent::go_on(float delta, const Vector2& wanted) const {
    constexpr float kFarthest = 250.0f, kSpeed = 800.0f;
    const CEntity* const her = who_plays();
    if (!her) return wanted;
    const Vector2 at_her = xy(her->place.place()), from_her = plane::minus(m_goal, at_her);
    Vector2 from = m_goal;
    if (const float far = length(from_her); plane::whole(kFarthest) < plane::whole(far)) {
        const float by = canonical(1.0f / far);
        from = {canonical(at_her.x + canonical(canonical(from_her.x * kFarthest) * by)), canonical(at_her.y + canonical(canonical(from_her.y * kFarthest) * by))};
    }
    const Vector2 way = plane::minus(wanted, from);
    const float far = length(way);
    if (!(canonical(delta * kSpeed) < far)) return wanted;
    if (!own()) return from;
    const float by = canonical(1.0f / far);
    const auto part = [&](float each) { return canonical(canonical(canonical(each * by) * kSpeed) * delta); };
    const Vector2 step{part(way.x), part(way.y)};
    const bool across = std::fabs(way.y) <= std::fabs(way.x);
    Vector2 at = from;
    do {
        at = plane::plus(at, step);
        const float share = across ? canonical(canonical(at.x - from.x) / way.x) : canonical(canonical(at.y - from.y) / way.y);
        if (plane::kOne < plane::whole(share)) return wanted;
    } while (delta > 0 && g_nav_mesh && g_nav_mesh->polygon_at(at, own()->m_through_blocks) == NavMesh::kNowhere);
    return at;
}

bool CBabyHatchlingAIComponent::goal_by_standing(CEntity& her, Vector2& goal) {
    static const StringId kElevator("useelevator"), kInElevator("DC_Baby"), kInHand("DC_Grab"), kDepth("fSnapZ");
    if (m_she_uses) {
        const CSmartObjectComponent* const uses = action_goes_on(her, kElevator) ? smart_object_at(her) : nullptr;
        const CEntity* const elevator = uses ? uses->m_usable.get() : nullptr;
        Vector3 joint{0, 0, 0};
        if ((elevator && place_of_joint(*elevator, kInElevator, &joint)) || place_of_joint(her, kInHand, &joint)) {
            goal = xy(joint);
            depth_to(joint.z);
            return true;
        }
    }
    const Vector3 at_her = her.place.place();
    if (!m_keeps_block && baby_movement_of(*entity)) {
        float depth = 220.0f;
        if (plays(her, "useinit")) depth = at_her.z;
        else m_values.get(section(), kDepth, &depth);
        depth_to(depth);
    }
    auto* const movement = dynamic_cast<CCharacterMovement*>(her.way(Way::kPlayerMovement));
    Collider* const its = movement ? movement->collider() : nullptr;
    if (!its) {
        goal = xy(at_her);
        return true;
    }
    if (!m_its || !g_nav_mesh) return false;
    for (int32_t i = 0; place_by_standing(i, her, *its, goal); ++i)
        if (g_nav_mesh->polygon_at(goal, m_its->m_through_blocks) != NavMesh::kNowhere) return true;
    return false;
}

// Behind her, or in front of her when it is on the other side: beside her head, beside her and over her feet; then the same three on the other side of her; then over her, and where she is.
bool CBabyHatchlingAIComponent::place_by_standing(int32_t number, CEntity& her, Collider& its, Vector2& place) {
    constexpr float kHigherHanging = 50.0f, kHigher = 25.0f;
    if (number > 7) return false;
    if (number == 7) {
        place = xy(her.place.place());
        return true;
    }
    const Bounds2& around = bounds_of(its);
    if (number == 6) {
        place = {canonical(canonical(around.least.x + around.most.x) * 0.5f), canonical(around.most.y + canonical(m_its->m_over * 2.0f))};
        return true;
    }
    const bool hangs = action_has(her, "Hang");
    if (!action_has(her, "Climbing")) m_right_side = (her.place.angles().y > 0) != hangs;
    const bool to_left = (m_right_side != m_other_side) == (number < 3);
    place.x = to_left ? canonical(around.least.x - m_its->m_beside) : canonical(around.most.x + m_its->m_beside);
    switch (number % 3) {
        case 0: place.y = hangs ? canonical(around.most.y + kHigherHanging) : around.most.y; break;
        case 1: place.y = canonical(canonical(canonical(around.least.y + around.most.y) * 0.5f) + kHigher); break;
        default: place.y = canonical(m_its->m_over + around.least.y); break;
    }
    return true;
}

// Around the ball as it holds on to a wall: over it is away from that.
bool CBabyHatchlingAIComponent::goal_by_ball(CEntity& her, Vector2& goal) const {
    constexpr float kQuarterTurn = 0x1.921fb6p+0f;
    auto* const ball = dynamic_cast<CMorphBallMovement*>(her.way(Way::kMorphBallMovement));
    Collider* const its = ball ? ball->collider() : nullptr;
    if (!its) {
        goal = xy(her.place.place());
        return true;
    }
    if (!m_its || !g_nav_mesh) return false;
    const bool holds = ball->moves_as == BallWay::kHolds && ball->kept_touch.m_collider.get();
    const Vector3& off = ball->kept_touch.m_contact.m_normal;
    const float angle = holds ? canonical(crt::f32_atan2(off.y, off.x) - kQuarterTurn) : 0.0f;
    const Bounds2& around = bounds_of(*its);
    const Vector2 middle{canonical(canonical(around.least.x + around.most.x) * 0.5f), canonical(canonical(around.least.y + around.most.y) * 0.5f)};
    for (int32_t i = 0; place_by_ball(i, her, *ball, *its, goal); ++i) {
        if (holds) goal = plane::plus(msr::turned(plane::minus(goal, middle), angle), middle);
        if (g_nav_mesh->polygon_at(goal, m_its->m_through_blocks) != NavMesh::kNowhere) return true;
    }
    return false;
}

// Behind it and over it, behind it, over it, and where it is.
bool CBabyHatchlingAIComponent::place_by_ball(int32_t number, const CEntity& her, const CMorphBallMovement& ball, Collider& its, Vector2& place) const {
    if (number > 3) return false;
    place = xy(her.place.place());
    const Bounds2& around = bounds_of(its);
    if (number < 2) {
        const float beside = canonical(m_its->m_beside + canonical(canonical(around.most.x - around.least.x) * 0.5f));
        Vector2 along = xy(ball.look);
        if (const float far = length(along); far != 0.0f) along = plane::times(along, canonical(1.0f / far));
        place = {canonical(place.x + canonical((m_other_side ? along.x : -along.x) * beside)), canonical(place.y + canonical(-along.y * beside))};
    }
    if (number == 0 || number == 2) place.y = canonical(place.y + canonical(m_its->m_over + canonical(canonical(around.most.y - around.least.y) * 0.5f)));
    return true;
}

}  // namespace msr::game
