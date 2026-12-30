#include "game/behavior/baby_behaviors.h"

#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/behavior/node_values.h"
#include "game/behavior/steered_ways.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_movement.h"
#include "game/world/blocks.h"
#include "game/world/entity_lists.h"
#include "game/world/nav_search.h"
#include "game/world/ridley_room.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;
using plane::xy;

constinit CClass CBabyHatchlingFollowAction::s_class = a_class<CBabyHatchlingFollowAction, CGotoAction>("CBabyHatchlingFollowAction");
constinit CClass CBabyHatchlingChangeSnap::s_class = a_class<CBabyHatchlingChangeSnap, CBaseAction>("CBabyHatchlingChangeSnap");
constinit CClass CBabyHatchlingTeleportOutOfFrustum::s_class = a_class<CBabyHatchlingTeleportOutOfFrustum, CBaseAction>("CBabyHatchlingTeleportOutOfFrustum");
constinit CClass CBabyHatchlingLockTargetBlock::s_class = a_class<CBabyHatchlingLockTargetBlock, CBaseAction>("CBabyHatchlingLockTargetBlock");
constinit CClass CBabyHatchlingIsSamusUsingCondition::s_class = a_class<CBabyHatchlingIsSamusUsingCondition, CBaseCondition>("CBabyHatchlingIsSamusUsingCondition");
constinit CClass CBabyHatchlingDistanceToTargetPointLessThan::s_class = a_class<CBabyHatchlingDistanceToTargetPointLessThan, CBaseCondition>("CBabyHatchlingDistanceToTargetPointLessThan");
constinit CClass CBabyHatchlingHasTargetBlock::s_class = a_class<CBabyHatchlingHasTargetBlock, CBaseCondition>("CBabyHatchlingHasTargetBlock");
constinit CClass CBabyHatchlingNavigateToTargetBlock::s_class = a_class<CBabyHatchlingNavigateToTargetBlock, CGotoAction>("CBabyHatchlingNavigateToTargetBlock");
constinit CClass CBabyHatchlingDestroyTargetBlock::s_class = a_class<CBabyHatchlingDestroyTargetBlock, CBaseAction>("CBabyHatchlingDestroyTargetBlock");
constinit CClass CBabyHatchlingOnUseAction::s_class = a_class<CBabyHatchlingOnUseAction, CGotoAction>("CBabyHatchlingOnUseAction");
constinit CClass CBabyHatchlingSamusShipAction::s_class = a_class<CBabyHatchlingSamusShipAction, CBaseAction>("CBabyHatchlingSamusShipAction");

void CBabyHatchlingFollowAction::declare(Declare<CBabyHatchlingFollowAction>& d) {
    using C = CBabyHatchlingFollowAction;
    d.field<&C::m_speed>("m_fRegularSpeed", 1.0f);
    d.field<&C::m_reached>("m_fTargetReachedDistance", 20.0f);
    d.field<&C::m_far>("m_fDistanceFar", 500.0f);
    d.field<&C::m_rest>("m_sRelaxAction", "relax");
    d.field<&C::m_run>("m_sRunningAction", "run");
    d.field<&C::m_special>("m_sRelaxSpecial", "relaxspecial");
    d.field<&C::m_specials>("m_iRelaxSpecialCount", 1);
    d.field<&C::m_special_chance>("m_fRelaxSpecialProbability", 0.1f);
    d.field<&C::m_between_specials>("m_fMinTimeBetweenSpecials", 2.0f);
    d.field<&C::m_turn>("m_sInvertPosition", "turn");
    d.field<&C::m_turns>("m_iInvertPositionCount", 1);
    d.field<&C::m_turn_chance>("m_fInvertPositionProbability", 0.1f);
    d.field<&C::m_between_turns>("m_fInvertPositionCheckFrequency", 2.0f);
    d.field<&C::m_turn_speed>("m_fInvertSpeed", 1.0f);
}

void CBabyHatchlingChangeSnap::declare(Declare<CBabyHatchlingChangeSnap>& d) {
    using C = CBabyHatchlingChangeSnap;
    d.field<&C::m_depth>("m_fInputZ", 0.0f);
    d.field<&C::m_depth_name>("m_sTargetZ", "");
    d.field<&C::m_speed>("m_fVelocity", 100.0f);
}

void CBabyHatchlingLockTargetBlock::declare(Declare<CBabyHatchlingLockTargetBlock>& d) { d.field<&CBabyHatchlingLockTargetBlock::m_locks>("m_bLocked", true); }

void CBabyHatchlingDistanceToTargetPointLessThan::declare(Declare<CBabyHatchlingDistanceToTargetPointLessThan>& d) {
    using C = CBabyHatchlingDistanceToTargetPointLessThan;
    d.field<&C::m_near>("m_fDistance", 0.0f);
    d.field<&C::m_to_block>("m_bUseBlock", false);
}

void CBabyHatchlingHasTargetBlock::declare(Declare<CBabyHatchlingHasTargetBlock>& d) { d.field<&CBabyHatchlingHasTargetBlock::m_for>("m_fTime", 0.0f); }

void CBabyHatchlingNavigateToTargetBlock::declare(Declare<CBabyHatchlingNavigateToTargetBlock>& d) {
    using C = CBabyHatchlingNavigateToTargetBlock;
    d.field<&C::m_far>("m_fDistanceFar", 500.0f);
    d.field<&C::m_least_speed>("m_fMinSpeed", 0.0f);
    d.field<&C::m_speed>("m_fSpeed", 1.0f);
    d.field<&C::m_reached>("m_fTargetReachedDistance", 20.0f);
    d.field<&C::m_stops>("m_bStopOnArrival", false);
}

void CBabyHatchlingDestroyTargetBlock::declare(Declare<CBabyHatchlingDestroyTargetBlock>& d) { d.field<&CBabyHatchlingDestroyTargetBlock::m_waits>("m_bWait", false); }

void CBabyHatchlingOnUseAction::declare(Declare<CBabyHatchlingOnUseAction>& d) {
    using C = CBabyHatchlingOnUseAction;
    d.field<&C::m_speed>("m_fSpeed", 1.0f);
    d.field<&C::m_run>("m_sRunningAction", "run");
    d.field<&C::m_special>("m_sRelaxSpecial", "relaxspecial");
    d.field<&C::m_exception>("m_sExceptionAction", "useelevator");
    d.field<&C::m_exception_speed>("m_fExceptionSpeed", 1.0f);
    d.field<&C::m_teleport_begins>("m_sTeleportInitAction", "teleportinit");
    d.field<&C::m_teleport_ends>("m_sTeleportEndAction", "teleportend");
}

void CBabyHatchlingSamusShipAction::declare(Declare<CBabyHatchlingSamusShipAction>& d) { d.field<&CBabyHatchlingSamusShipAction::m_path>("m_sPath", ""); }

namespace {

constexpr int32_t kFast = 0x42960000;                // 75: who moves faster than that doesn't rest. Compared as whole numbers
constexpr uint32_t kDrawn = 0x7FFF;

// FIX (A): the original asks hers without looking whether there is one.
bool is_in_air(const CEntity* who) {
    const auto* const movement = who ? static_cast<const CMovementComponent*>(who->way(Way::kMovement)) : nullptr;
    return movement && movement->in_air;
}
int32_t whole_speed(const CEntity* who) {
    const auto* const movement = who ? static_cast<const CMovementComponent*>(who->way(Way::kMovement)) : nullptr;
    return movement ? plane::whole(movement->real_speed_length) : 0;
}
bool aims_freely(const CEntity* who) {
    const auto* const aim = who ? static_cast<const CAimComponent*>(who->way(Way::kAim)) : nullptr;
    return aim && aim->m_state == AimState::kFree;
}

// How near a place of its way counts as reached: at the last one of a path that it follows, and doesn't steer along, something else.
float reached_at(const CAINavigationComponent& navigation, float last) {
    const NavigationMode* const mode = navigation.mode();
    const auto* const follows = mode && mode->m_kind == NavigationOrder::Kind::kFollowPath ? dynamic_cast<const FollowingMode*>(mode) : nullptr;
    return follows && !follows->m_has_next ? last : 80.0f;
}

}  // namespace

bool CBabyHatchlingFollowAction::plays(const StringId& part) const {
    const CAnimationComponent* const its = animation_of(*m_entity);
    return its && its->m_tree && its->m_tree->plays(part.c_str(), false);
}

void CBabyHatchlingFollowAction::play(const StringId& action, float seconds, int32_t frame) const {
    if (CAnimationComponent* const its = animation_of(*m_entity)) its->play(action, seconds, kOnlyAfter, frame);
}

void CBabyHatchlingFollowAction::play_rest() const { play(m_rest, plays(m_special) ? 0.5f : 2.5f, 20); }

bool CBabyHatchlingFollowAction::find_goal() {
    const CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    if (!ai || !ai->m_has_goal) return false;
    m_goal = ai->m_goal;
    return true;
}

bool CBabyHatchlingFollowAction::set_off(const Vector2& from) {
    const CEnemyMovement* const movement = enemy_movement_of(m_entity);
    if (!find_way(*g_nav_mesh, movement ? movement->half_side() : 0.0f, from, m_goal, goes_through_blocks(m_entity), m_way)) return false;
    CAINavigationComponent* const navigation = goes_by(m_entity);
    if (!navigation) return true;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kSteer;
    order.follow.path = &m_way;
    order.follow.type = PathOrder::Type::kOnce;
    navigation->order(order, true);
    return true;
}

// FIX (A): in a level without a file of its polygons there is no way, here and in run(); the original reads through null.
void CBabyHatchlingFollowAction::begin() {
    const CAIComponent* const ai = ai_of(m_entity);
    if (ai && ai->own()) {
        if (CAINavigationComponent* const navigation = goes_by(m_entity)) navigation->order(to_stand(*m_entity), true);
        if (find_goal() && enemy_movement_of(m_entity) && g_nav_mesh) {
            const bool through_blocks = goes_through_blocks(m_entity);
            m_from = xy(m_entity->place.place());
            m_own_polygon = g_nav_mesh->polygon_at(m_from, through_blocks);
            m_goal_polygon = g_nav_mesh->polygon_at(m_goal, through_blocks);
            set_off(m_from);
        }
    }
    m_time_is_slow = g_time_speed != 1.0f;
    m_state = State::kRests;
    play_rest();
    m_speed_now = m_speed;
    m_both_chances = canonical(m_turn_chance + m_special_chance);
}

BehaviorStatus CBabyHatchlingFollowAction::run(float delta) {
    if (m_hurries_for > 0) m_hurries_for = canonical(m_hurries_for - delta);
    const bool was_slow = m_time_is_slow;
    m_time_is_slow = g_time_speed != 1.0f;
    if (m_time_is_slow) m_hurries_for = 1.0f;
    BehaviorStatus how = kFailed;
    CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    if (ai && was_slow && !m_time_is_slow) ai->jump_out_of_view();
    if (ai && ai->own() && find_goal() && g_nav_mesh) {
        const CAINavigationComponent* const navigation = goes_by(m_entity);
        const SteeringMode* const steers = navigation ? steering_of(*navigation) : nullptr;
        const LevelPath* const path = steers ? steers->m_follow.path.value_or(nullptr) : nullptr;
        const bool at_last = steers && (!path || path->lines.empty() || path->lines[0].empty() || steers->goes_to_last());
        const bool through_blocks = goes_through_blocks(m_entity);
        const Vector2 here = xy(m_entity->place.place());
        if (const uint16_t own = g_nav_mesh->polygon_at(here, through_blocks); own != NavMesh::kNowhere) m_own_polygon = own, m_from = here;
        const uint16_t there = g_nav_mesh->polygon_at(m_goal, through_blocks);
        if (at_last || m_own_polygon == NavMesh::kNowhere || there == NavMesh::kNowhere || m_goal_polygon != there || m_own_polygon == there) {
            m_goal_polygon = there;
            set_off(m_from);
        }
        say_how();
        how = kRunning;
    }
    change_state();
    find_side();
    m_may_choose = false;
    return how;
}

void CBabyHatchlingFollowAction::say_how() {
    constexpr float kNearHer = 40000.0f;             // 200, squared
    constexpr int32_t kHardly = 0x3DCCCCCD, kMostHurried = 0x3FC00000, kComes = 0x3F333333;   // 0.1, 1.5, 0.7
    CAINavigationComponent* const navigation = goes_by(m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (!navigation || !target) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kSteer;
    SteerOrder& its = order.steer;
    if (m_state == State::kTurns) {
        order.how_much = m_speed_now;
        order.follow.change_a_second = 100.0f;
        its.turns_back_below = -1.0f, its.turns_at_once = false;
        its.keeps_off = false;
        its.brakes_before = false, its.is_slow_after = false;
        its.ends = true, its.stops_at_last = true;
        navigation->order(order, false);
        return;
    }
    const Vector3 here = m_entity->place.place(), at_her = target->place.place();
    const Vector2 off = plane::minus(xy(here), m_goal);
    m_away = canonical(std::sqrt(plane::dot(off, off)));
    float much = m_speed_now;
    if (m_away <= m_far && m_entity->way(Way::kMovement) && target->way(Way::kMovement)) {
        const float over = canonical(m_far - m_reached);
        const float share = plane::whole(over) > kHardly ? canonical(canonical(m_away - m_reached) / over) : 0.0f;
        much = m_reached < m_away ? canonical(share * m_speed_now) : 0.0f;
    }
    const bool hurries = m_hurries_for > 0;
    if (hurries && plane::whole(much) > kMostHurried) much = 1.5f;
    order.how_much = much;
    order.follow.change_a_second = hurries ? 15.0f : 5.0f;
    const Vector2 from_her{canonical(here.x - at_her.x), canonical(here.y - at_her.y)};
    if (plane::whole(plane::dot(from_her, from_her)) < plane::whole(kNearHer)) {
        const CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
        const Vector2 moved = ai && ai->m_has_goal ? plane::over_length(ai->m_goal_moved) : Vector2{0, 0};
        order.follow.change_a_second = plane::whole(plane::dot(moved, plane::over_length(off))) >= kComes ? 1.0f : 3.0f;   // the goal comes to it
    }
    its.turns_back_by = 5.0f, its.turns_back_below = -0.5f, its.turns_at_once = true;
    its.keeps_off = true, its.keeps_off_beyond = 400.0f, its.keeps_off_by = 0.5f;
    its.keeps_off_others = false;
    its.brakes_before = true, its.is_slow_after = true, its.brakes_by = 3.0f, its.brakes_within = kNearHer;
    its.ends = false, its.stops_at_last = true;
    its.keeps_to_line = true, its.keeps_to_line_by = 5.0f, its.speed_off_line = 0.5f;
    order.follow.reached_at = reached_at(*navigation, 10.0f);
    navigation->order(order, false);
}

void CBabyHatchlingFollowAction::change_state() {
    const CEntity* const her = target_of(*m_entity);
    const bool is_free = !animation_of(*m_entity);   // of an action that has to last
    State next = m_state;
    switch (m_state) {
        case State::kRests: next = choose(); break;
        case State::kRuns: next = is_in_air(her) ? State::kRuns : State::kRests; break;
        case State::kPlays:
            if (is_in_air(her)) next = State::kRuns;
            else if (whole_speed(m_entity) > kFast || !(is_free || plays(m_special)) || aims_freely(her)) next = State::kRests;
            break;
        case State::kTurns:
            if (is_in_air(her)) next = State::kRuns;
            else if (!(is_free || plays(m_turn)) || aims_freely(her)) next = State::kRests;
            if (next != State::kTurns) m_speed_now = m_speed;
            break;
    }
    if (next == m_state) return;
    m_state = next;
    switch (next) {
        case State::kRests: play_rest(); break;
        case State::kRuns: play(m_run, plays(m_special) ? 0.5f : 2.5f, 0); break;
        case State::kPlays: play_special(); break;
        case State::kTurns:
            if (CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity)) {
                ai->m_other_side = !ai->m_other_side;
                play_turn();
                m_speed_now = m_turn_speed;
            }
            break;
    }
}

// Something of its own, or to her other side: the one more likely after the other.
CBabyHatchlingFollowAction::State CBabyHatchlingFollowAction::choose() const {
    constexpr float kOne = 0x1.0002p-15f;            // of the numbers drawn
    const CEntity* const her = target_of(*m_entity);
    if (is_in_air(her)) return State::kRuns;
    if (!animation_of(*m_entity) || !m_may_choose || whole_speed(m_entity) >= kFast || aims_freely(her)) return m_state;
    if (!baby_ai_of(m_entity) || CBabyHatchlingAIComponent::stands_at_smart_object()) return m_state;
    const float drawn = canonical(float(crt::random() & kDrawn) * kOne);
    if (m_special_chance < drawn) {
        if (m_both_chances < drawn) return m_state;
        return !m_turned_last || m_turns > 1 ? State::kTurns : State::kPlays;
    }
    return !m_turned_last && m_specials < 2 ? State::kTurns : State::kPlays;
}

int32_t CBabyHatchlingFollowAction::another(int32_t of, bool same_kind) const {
    constexpr int kTries = 5;
    int32_t number = 0;
    for (int tries = kTries; tries > 0; --tries) {
        number = crt::divide(int32_t(crt::random() & kDrawn), of).remainder;
        if (!same_kind || number != m_last) break;
    }
    return number;
}

void CBabyHatchlingFollowAction::play_special() {
    if (!animation_of(*m_entity) || m_specials <= 0) return;
    const int32_t number = another(m_specials, !m_turned_last);
    play(StringId((m_special.c_str() + std::to_string(number)).c_str()), 0.5f, 0);
    m_last = number;
    m_turned_last = false;
}

void CBabyHatchlingFollowAction::play_turn() {
    if (!animation_of(*m_entity) || m_turns <= 0) return;
    const int32_t number = another(m_turns, m_turned_last);
    const CEntity* const her = game_entities().m_player.get();
    const float to_her = her ? canonical(her->place.place().x - m_entity->place.place().x) : 0.0f;   // FIX (A): nobody plays
    play(StringId((m_turn.c_str() + std::to_string(number) + (to_her >= 0 ? "l" : "r")).c_str()), 0.12f, 0);
    m_last = number;
    m_turned_last = true;
}

void CBabyHatchlingFollowAction::find_side() const {
    CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    if (!ai || !ai->m_other_side) return;
    bool stays = false;
    if (m_state != State::kRuns) {
        if (whole_speed(target_of(*m_entity)) > kFast) {
            if (plays(m_turn)) play_rest();
        } else {
            stays = !aims_freely(game_entities().m_player.get());
        }
    }
    ai->m_other_side = stays;
}

void CBabyHatchlingFollowAction::ends(BehaviorStatus) {
    if (!m_entity) return;                           // FIX (A): the original reads through null
    if (CAINavigationComponent* const navigation = goes_by(m_entity)) navigation->order(to_stand(*m_entity), true);
    if (CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity)) ai->m_other_side = false;
}

void CBabyHatchlingChangeSnap::begin() {
    CBabyHatchlingMovement* const movement = baby_movement_of(*m_entity);
    m_goes = movement ? kRunning : kFailed;
    if (!movement) return;
    m_to = m_depth;
    if (!m_depth_name.empty()) find_number(m_entity, m_depth_name, &m_to);
    movement->m_depth_to = m_to;
    movement->m_depth_speed = m_speed;
}

BehaviorStatus CBabyHatchlingChangeSnap::run(float) {
    constexpr int32_t kHardly = 0x3DCCCCCD;          // 0.1
    const CBabyHatchlingMovement* const movement = baby_movement_of(*m_entity);
    if (!movement) return kFailed;
    return plane::whole(std::fabs(canonical(m_to - movement->m_depth))) < kHardly ? kSuccess : m_goes;
}

void CBabyHatchlingTeleportOutOfFrustum::begin() {
    CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    m_went = ai && ai->jump_out_of_view() ? kSuccess : kFailed;
}

void CBabyHatchlingLockTargetBlock::begin() {
    CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    m_went = ai ? kSuccess : kFailed;
    if (ai) ai->m_keeps_block = m_locks;
}

bool CBabyHatchlingIsSamusUsingCondition::holds() const {
    const CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    return ai && ai->m_she_uses;
}

bool CBabyHatchlingDistanceToTargetPointLessThan::holds() const {
    const CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    if (!ai || (m_to_block ? !ai->m_block : !ai->m_has_goal)) return false;
    const Vector2 way = plane::minus(m_to_block ? middle_of(*ai->m_block) : ai->m_goal, xy(m_entity->place.place()));
    return canonical(plane::dot(way, way)) < canonical(m_near * m_near);
}

bool CBabyHatchlingHasTargetBlock::holds() const {
    constexpr int32_t kHardlyMoves = 0x41200000;     // 10
    const CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    if (!ai || !ai->m_block || (m_for > 0 && m_for > ai->m_block_for)) return false;
    return whole_speed(game_entities().m_player.get()) < kHardlyMoves;
}

void CBabyHatchlingNavigateToTargetBlock::begin() {
    CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    if (!ai) return;
    CAINavigationComponent* const navigation = goes_by(m_entity);
    if (navigation) navigation->order(to_stand(*m_entity), true);
    m_goes = ai->m_block ? kRunning : kFailed;
    if (!ai->m_block) return;
    m_goal = middle_of(*ai->m_block);
    if (!navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kSteer;
    order.follow.path = &ai->m_block_way;
    order.follow.type = PathOrder::Type::kOnce;
    order.follow.change_a_second = 5.0f;
    SteerOrder& its = order.steer;
    its.turns_back_by = 8.0f, its.turns_at_once = true;
    its.ends = false, its.stops_at_last = true;
    its.keeps_off_others = false;
    its.brakes_before = false, its.is_slow_after = false;
    its.keeps_to_line = true, its.keeps_to_line_by = 5.0f, its.speed_off_line = 0.5f;
    navigation->order(order, true);
}

BehaviorStatus CBabyHatchlingNavigateToTargetBlock::run(float) {
    if (m_goes == kRunning && say_how() && m_stops) m_goes = kSuccess;
    return m_goes;
}

bool CBabyHatchlingNavigateToTargetBlock::say_how() {
    CAINavigationComponent* const navigation = goes_by(m_entity);
    if (!navigation || !target_of(*m_entity)) return false;
    bool is_there = false;
    float much = m_speed;
    const Vector2 way = plane::minus(m_goal, xy(m_entity->place.place()));
    const float far = canonical(std::sqrt(canonical(plane::dot(way, way))));
    if (far <= m_far && m_entity->way(Way::kMovement)) {
        is_there = far <= m_reached;
        const float faster = canonical(m_speed - m_least_speed);
        much = is_there ? 0.0f : canonical(canonical(canonical(faster * canonical(far - m_reached)) / canonical(m_far - m_reached)) + m_least_speed);
    }
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kSteer;
    order.how_much = much;
    order.follow.change_a_second = 5.0f;
    SteerOrder& its = order.steer;
    its.turns_back_by = 8.0f, its.turns_back_below = -0.5f, its.turns_at_once = true;
    its.ends = false, its.stops_at_last = true;
    its.brakes_before = true, its.brakes_by = 3.0f, its.brakes_within = 40000.0f;
    order.follow.reached_at = reached_at(*navigation, m_reached);
    navigation->order(order, false);
    return is_there;
}

void CBabyHatchlingNavigateToTargetBlock::ends(BehaviorStatus) {
    if (CAINavigationComponent* const navigation = goes_by(m_entity)) navigation->order(to_stand(*m_entity), true);
}

// FIX (A): without the level's blocks the original reads through null.
void CBabyHatchlingDestroyTargetBlock::begin() {
    CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    Block* const block = ai && g_level_blocks ? ai->m_block : nullptr;
    m_block = block;
    m_went = block ? kSuccess : kFailed;
    if (!block) return;
    g_level_blocks->set_state(*block, BlockState::kBroken, false);
    ai->find_block();
}

BehaviorStatus CBabyHatchlingDestroyTargetBlock::run(float) { return m_waits && m_block && m_went == kSuccess && m_block->m_state != BlockState::kBroken ? kRunning : m_went; }

bool CBabyHatchlingOnUseAction::find_goal() {
    const CBabyHatchlingAIComponent* const ai = baby_ai_of(m_entity);
    if (!ai || !ai->m_has_goal) return false;
    m_goal = ai->m_goal;
    return true;
}

void CBabyHatchlingOnUseAction::go() const {
    CAINavigationComponent* const navigation = goes_by(m_entity);
    if (!navigation) return;
    const CEntity* const her = game_entities().m_player.get();
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = her && action_goes_on(*her, m_exception) ? m_exception_speed : m_speed;
    order.place = plane::flat(m_goal);
    navigation->order(order, true);
}

void CBabyHatchlingOnUseAction::begin() {
    CAnimationComponent* const its = animation_of(*m_entity);
    if (baby_ai_of(m_entity) && target_of(*m_entity)) {
        if (CAINavigationComponent* const navigation = goes_by(m_entity)) navigation->order(to_stand(*m_entity), true);
        if (find_goal()) go();
    }
    if (its) its->play(m_run, its->m_tree && its->m_tree->plays(m_special.c_str(), false) ? 0.5f : 2.5f, kOnlyAfter);
    m_played = false;
}

BehaviorStatus CBabyHatchlingOnUseAction::run(float) {
    const CEntity* const target = baby_ai_of(m_entity) ? target_of(*m_entity) : nullptr;
    if (!m_played) {
        static const StringId kBegins("useteleporterinit"), kEnds("useteleporterend");
        const CEntity* const her = game_entities().m_player.get();
        const StringId& what = !her || !animation_of(*her) ? m_run : action_goes_on(*her, kBegins) ? m_teleport_begins : action_goes_on(*her, kEnds) ? m_teleport_ends : m_run;
        if (CAnimationComponent* const its = animation_of(*m_entity)) m_played = its->play(what);
    }
    if (!target || !find_goal()) return kFailed;
    go();
    return kRunning;
}

void CBabyHatchlingOnUseAction::ends(BehaviorStatus) {
    if (CAINavigationComponent* const navigation = goes_by(m_entity)) navigation->order(to_stand(*m_entity), true);
}

float CBabyHatchlingSamusShipAction::where_she_is() const {
    constexpr float kEnd = 1400.0f;
    const CEntity* const her = m_way ? target_of(*m_entity) : nullptr;
    if (!her) return 0.5f;
    const float from = canonical(m_room.least.x + kEnd), to = canonical(m_room.most.x - kEnd);
    const float share = canonical(canonical(her->place.place().x - from) / canonical(to - from));
    return share <= 0 ? 0.0f : share >= 1 ? 1.0f : share;
}

void CBabyHatchlingSamusShipAction::put_at(float share) const {
    if (!m_way || !target_of(*m_entity)) return;
    float before = 0;
    for (size_t i = 0; i < m_parts.size(); ++i) {
        const float with = canonical(m_parts[i] + before);
        if (!(with > share)) {
            before = with;
            continue;
        }
        const float part = canonical(canonical(share - before) / m_parts[i]);
        const Vector3 &from = m_way->lines[0][i], &to = m_way->lines[0][i + 1];
        const auto between = [part](float a, float b) { return canonical(a + canonical(canonical(b - a) * part)); };
        m_entity->place.put_at({between(from.x, to.x), between(from.y, to.y), between(from.z, to.z)});
        return;
    }
}

// FIX (A): in a level without that path, or with one of no line, the original reads through null.
void CBabyHatchlingSamusShipAction::begin() {
    m_last = -1;
    m_way = level_path(m_path.c_str());
    if (m_way && m_way->lines.empty()) m_way = nullptr;
    m_parts.clear();
    if (m_way) {
        const std::vector<Vector3>& line = m_way->lines[0];
        float all = 0;
        for (size_t i = 1; i < line.size(); ++i) {
            const float x = canonical(line[i - 1].x - line[i].x), y = canonical(line[i - 1].y - line[i].y), z = canonical(line[i - 1].z - line[i].z);
            m_parts.push_back(canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))));
            all = canonical(all + m_parts.back());
        }
        for (float& each : m_parts) each = canonical(each / all);
    }
    if (const auto room = ridleys_room()) m_room = *room;
    m_at = where_she_is();
    put_at(m_at);
}

BehaviorStatus CBabyHatchlingSamusShipAction::run(float delta) {
    constexpr float kQuarter = 0x1.921fb6p+0f;       // of a turn
    static const StringId kPlays("ridleystage2special"), kSpecials[] = {StringId("ridleystage2special0"), StringId("ridleystage2special1"), StringId("ridleystage2special2")};
    const float there = where_she_is();
    const float half = canonical(delta * 0.5f);      // a step of two seconds goes all the way
    if (plane::whole(half) >= 0x3F800000) {
        m_at = there;
    } else if (half >= 0) {
        const float much = crt::f32_sin(canonical(half * kQuarter));
        m_at = canonical(canonical(canonical(1.0f - much) * m_at) + canonical(there * much));
    }
    put_at(m_at);
    CAnimationComponent* const its = animation_of(*m_entity);
    if (its && !(its->m_tree && its->m_tree->plays(kPlays.c_str(), false))) {
        int32_t which = crt::divide(int32_t(crt::random() & kDrawn), 3).remainder;
        if (which == m_last) which = which == 2 ? 0 : which + 1;
        its->play(kSpecials[which]);
        m_last = which;
    }
    return kRunning;
}

}  // namespace msr::game
