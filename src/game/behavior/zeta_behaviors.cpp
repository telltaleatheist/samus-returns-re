#include "game/behavior/zeta_behaviors.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/behavior_tree.h"
#include "game/behavior/node_values.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/entity.h"
#include "game/world/zeta_ai.h"

namespace msr::game {

using crt::canonical;
using Surface = CZetaMovement::Surface;

constinit CClass CZetaIsOnSurfaceTypeCondition::s_class = a_class<CZetaIsOnSurfaceTypeCondition, CBaseCondition>("CZetaIsOnSurfaceTypeCondition");
constinit CClass CZetaNumAttacksOnCurrentSurfaceCondition::s_class =
    a_class<CZetaNumAttacksOnCurrentSurfaceCondition, CBaseCondition>("CZetaNumAttacksOnCurrentSurfaceCondition");
constinit CClass CZetaTimeWithoutAttackingOnCurrentSurfaceCondition::s_class =
    a_class<CZetaTimeWithoutAttackingOnCurrentSurfaceCondition, CBaseCondition>("CZetaTimeWithoutAttackingOnCurrentSurfaceCondition");
constinit CClass CZetaChaseTargetAction::s_class = a_class<CZetaChaseTargetAction, CChaseTargetAction>("CZetaChaseTargetAction");
constinit CClass CZetaStoreAttackInitPosInBlcAction::s_class = a_class<CZetaStoreAttackInitPosInBlcAction, CBaseAction>("CZetaStoreAttackInitPosInBlcAction");
constinit CClass CZetaWaitForTargetAction::s_class = a_class<CZetaWaitForTargetAction, CBaseAction>("CZetaWaitForTargetAction");
constinit CClass CZetaClimbUpWallAction::s_class = a_class<CZetaClimbUpWallAction, CBaseAction>("CZetaClimbUpWallAction");
constinit CClass CZetaClimbDownWallAction::s_class = a_class<CZetaClimbDownWallAction, CBaseAction>("CZetaClimbDownWallAction");
constinit CClass CZetaTurnOnWallAction::s_class = a_class<CZetaTurnOnWallAction, CBaseAction>("CZetaTurnOnWallAction");

namespace {

using Compare = CFloatCondition::Compare;
constexpr Choices<Compare>::Choice kCompareNames[] = {
    {"<", Compare::kLess}, {"<=", Compare::kLessOrEqual}, {"==", Compare::kEqual}, {">=", Compare::kGreaterOrEqual}, {">", Compare::kGreater},
};
constexpr Choices<Compare> kCompare{kCompareNames, Compare::kNone};
constexpr Choices<Surface>::Choice kSurfaceNames[] = {{"Floor", Surface::kFloor}, {"Wall", Surface::kWall}, {"Ceil", Surface::kCeiling}};
constexpr Choices<Surface> kSurface{kSurfaceNames, Surface::kNone};   // @ 0x005E50D4, 0x005E5110
using OnWall = CZetaIsOnSurfaceTypeCondition::OnWall;
constexpr Choices<OnWall>::Choice kOnWallNames[] = {{"Upright", OnWall::kUpright}, {"UpsideDown", OnWall::kUpsideDown}};
constexpr Choices<OnWall> kOnWall{kOnWallNames, OnWall::kAny};        // @ 0x005E521C, 0x005E5248

constexpr float kFromSurface = 101;                  // its place from the floor, a wall or the ceiling
constexpr float kFromEnd = 600;                      // of its arena

CZetaAIComponent* zeta_of(const CEntity* entity) { return entity ? dynamic_cast<CZetaAIComponent*>(entity->way(Way::kAI)) : nullptr; }
CZetaMovement* moves_of(const CEntity* entity) { return entity ? dynamic_cast<CZetaMovement*>(entity->way(Way::kEnemyMovement)) : nullptr; }

NavigationOrder to_stand(const Vector3& place, float how_much) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = how_much;
    order.place = place;
    return order;
}

CAINavigationComponent* navigation_for(const CEntity* entity) { return ai_of(entity) ? navigation_of(*entity) : nullptr; }

BehaviorStatus status_of(ZetaClimb how) {
    return how == ZetaClimb::kDone ? BehaviorStatus::kSuccess : how == ZetaClimb::kFailed ? BehaviorStatus::kFailed : BehaviorStatus::kRunning;
}

// How far an action carries the creature that is turned so, as its tags say. In 0x00353C7C
Vector3 way_of(const CAnimationComponent& animation, const Action& action, const Vector3& angles) {
    const Matrix moves = animation.motion(0, action.seconds, &action, true, true, kMotionPlace);
    return turned(turn_by(angles), {moves.rows[0][3], moves.rows[1][3], moves.rows[2][3]});
}

// Its action still plays, and is over at its end.
ZetaClimb look_at_action(const CEntity& entity, const StringId& name) {
    const CAnimationComponent* const animation = animation_of(entity);
    if (!animation || !action_goes_on(entity, name)) return ZetaClimb::kFailed;
    return animation->is_over() ? ZetaClimb::kDone : ZetaClimb::kGoesOn;
}

// Pushes it for a time, over what its action does, so that it comes to a place though the action alone would carry it elsewhere. @ 0x00345CA0, 0x003455F4
void push_to_end(CMovementComponent& moves, float seconds, float action_seconds, const Vector3& action_way, const Vector3& from, const Vector3& end) {
    constexpr int32_t kHardly = 0x34000000;
    if (std::bit_cast<int32_t>(action_seconds) <= kHardly) return;
    if (!(seconds < action_seconds)) seconds = action_seconds;
    if (std::bit_cast<int32_t>(seconds) <= kHardly) return;
    const float rate = canonical(1.0f / seconds);
    const auto of = [rate](float to, float at, float way) { return canonical(canonical(to - canonical(at + way)) * rate); };
    moves.push = {of(end.x, from.x, action_way.x), of(end.y, from.y, action_way.y), of(end.z, from.z, action_way.z)};
    moves.push_leaves = {1, 1, 1};
    moves.push_seconds = seconds;
}

float at_most_a_fifth(float seconds) { return 0.2f < seconds ? 0.2f : seconds; }

// The action that moves it now, or null.
const Action* moving_action(const CAnimationComponent& animation) {
    const CAnimatedNode* const mover = animation.m_tree ? animation.m_tree->m144 : nullptr;
    return mover ? mover->m_playing.m28 : nullptr;
}

void listen(ObjectRef& kept, CAnimationComponent* to, ActionEndListener& who) {
    if (auto* const last = static_cast<CAnimationComponent*>(kept.get())) last->stop_listening(who);
    kept.clear();
    if (!to) return;
    kept = ObjectRef(to);
    to->listen(who);
}

}  // namespace

void CZetaIsOnSurfaceTypeCondition::declare(Declare<CZetaIsOnSurfaceTypeCondition>& d) {
    using C = CZetaIsOnSurfaceTypeCondition;
    d.choice<&C::m_before, kSurface>("m_ePrevSurfaceType", "None");
    d.choice<&C::m_now, kSurface>("m_eCurrentSurfaceType", "None");
    d.choice<&C::m_on_wall, kOnWall>("m_eCurrentOnWallRequiredOrientation", "None");
}
void CZetaNumAttacksOnCurrentSurfaceCondition::declare(Declare<CZetaNumAttacksOnCurrentSurfaceCondition>& d) {
    using C = CZetaNumAttacksOnCurrentSurfaceCondition;
    d.field<&C::m_number>("m_iCheckNumAttacks", 0);
    d.field<&C::m_number_name>("m_sCheckNumAttacks", "");
    d.choice<&C::m_compare, kCompare>("m_eCompareOperator", "<=");
}
void CZetaTimeWithoutAttackingOnCurrentSurfaceCondition::declare(Declare<CZetaTimeWithoutAttackingOnCurrentSurfaceCondition>& d) {
    using C = CZetaTimeWithoutAttackingOnCurrentSurfaceCondition;
    d.field<&C::m_seconds>("m_fValue", 0.0f);
    d.choice<&C::m_compare, kCompare>("m_eCompareOperator", "<=");
}
void CZetaStoreAttackInitPosInBlcAction::declare(Declare<CZetaStoreAttackInitPosInBlcAction>& d) { d.field<&CZetaStoreAttackInitPosInBlcAction::m_value>("m_sPropName", ""); }
void CZetaClimbUpWallAction::declare(Declare<CZetaClimbUpWallAction>& d) { d.field<&CZetaClimbUpWallAction::m_attacks_allowed>("m_bAttacksAllowed", true); }

bool CZetaIsOnSurfaceTypeCondition::holds() const {
    CZetaMovement* const moves = moves_of(m_entity);
    if (!moves) return false;
    moves->find_surface(0);
    if (m_now != Surface::kNone && moves->surface != m_now) return false;
    if (m_now == Surface::kWall && m_on_wall != OnWall::kAny && static_cast<int32_t>(moves->on_wall()) != static_cast<int32_t>(m_on_wall)) return false;
    return m_before == Surface::kNone || moves->surface_before == m_before;
}

bool CZetaNumAttacksOnCurrentSurfaceCondition::holds() const {
    CZetaAIComponent* const ai = zeta_of(m_entity);
    if (!ai) return false;
    int32_t number = m_number;
    if (!m_number_name.empty()) find_value<int32_t>(m_entity, m_number_name, &number);
    const int32_t its = ai->attacks_here();
    switch (m_compare) {
        case Compare::kLess: return its < number;
        case Compare::kLessOrEqual: return its <= number;
        case Compare::kEqual: return its == number;
        case Compare::kGreaterOrEqual: return its >= number;
        case Compare::kGreater: return its > number;
        default: return false;
    }
}

bool CZetaTimeWithoutAttackingOnCurrentSurfaceCondition::holds() const {
    const CZetaAIComponent* const ai = zeta_of(m_entity);
    if (!ai) return false;
    const float its = ai->m_since_attack_here;
    const bool alike = canonical(m_seconds - 0.001f) <= its && canonical(m_seconds + 0.001f) >= its;
    switch (m_compare) {
        case Compare::kLess: return its < m_seconds;
        case Compare::kLessOrEqual: return its < m_seconds || alike;
        case Compare::kEqual: return alike;
        case Compare::kGreaterOrEqual: return its > m_seconds || alike;
        case Compare::kGreater: return its > m_seconds;
        default: return false;
    }
}

BehaviorStatus CZetaStoreAttackInitPosInBlcAction::run(float) {
    constexpr float kFromIt = 200;
    if (!m_entity) return BehaviorStatus::kFailed;
    Vector3 place = m_entity->place.place();
    CZetaMovement* const moves = moves_of(m_entity);
    CZetaAIComponent* const ai = zeta_of(m_entity);
    Collider* const its = moves && ai ? moves->collider() : nullptr;   // FIX (A): without these two the original reads through null
    if (its) {
        if (its->m_bounds_are_old) its->find_bounds();
        const Bounds2 box = its->m_bounds, arena = ai->m_arena;
        float left = canonical(canonical(box.least.x - kFromIt) - canonical(arena.least.x + kFromEnd));
        if (0 > left) left = 0;
        float right = canonical(canonical(arena.most.x - kFromEnd) - canonical(box.most.x + kFromIt));
        if (0 > right) right = 0;
        const float all = canonical(left + right);
        if (all > 0) {
            const float at = canonical(canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f) * all);
            place.x = at < left ? canonical(arena.least.x + canonical(at + kFromEnd)) : canonical(box.most.x + canonical(at + kFromIt));
        }
        const Surface on = moves->surface_now();
        if (on == Surface::kFloor) place.y = canonical(arena.least.y + kFromSurface);
        else if (on == Surface::kCeiling) place.y = canonical(arena.most.y - kFromSurface);
    }
    if (CAIComponent* const values = ai_of(m_entity)) values->m_values.set(CAIComponent::section(), m_value, place);
    return BehaviorStatus::kSuccess;
}

void CZetaWaitForTargetAction::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CZetaWaitForTargetAction::begin() {
    m_is_there = false;
    if (!m_entity) return;
    if (CEnemyMovement* const moves = enemy_movement_of(m_entity)) listen_to(moves);
    m_goal = m_entity->place.place();
    const CZetaAIComponent* const ai = zeta_of(m_entity);
    const CEntity* const target = ai ? target_of(*m_entity) : nullptr;
    if (!target) return;
    const float left = ai->m_arena.least.x, right = ai->m_arena.most.x;
    const bool goes_left = target->place.place().x > canonical(canonical(left + right) * 0.5f);
    m_goal.x = goes_left ? canonical(left + kFromEnd) : canonical(right - kFromEnd);
    m_looks = {goes_left ? 1.0f : -1.0f, 0, 0};
}

BehaviorStatus CZetaWaitForTargetAction::run(float) {
    constexpr float kNear = 625;                     // 25 units
    CAINavigationComponent* const navigation = navigation_for(m_entity);
    if (!navigation) return BehaviorStatus::kFailed;
    NavigationOrder order = to_stand(m_goal, m_is_there ? 0.0f : 1.0f);
    order.look = m_looks;
    if (!m_is_there) {
        const Vector3 at = m_entity->place.place();
        order.look = Vector3{m_goal.x > at.x ? 1.0f : -1.0f, 0, 0};
        const float x = canonical(m_goal.x - at.x), y = canonical(m_goal.y - at.y), z = canonical(m_goal.z - at.z);
        m_is_there = plane::whole(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))) < plane::whole(kNear);
    }
    navigation->order(order, true);
    return BehaviorStatus::kRunning;
}

void CZetaWaitForTargetAction::ends(BehaviorStatus) {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (CAINavigationComponent* const navigation = navigation_for(m_entity); target && navigation) navigation->order(to_stand(target->place.place(), 0), true);
    if (enemy_movement_of(m_entity)) listen_to(nullptr);
}

void CZetaClimbUpWallAction::listen_to(CAnimationComponent* animation) { listen(m_listened, animation, *this); }

void CZetaClimbUpWallAction::begin() {
    m_how = ZetaClimb::kGoesOn;
    if (CAIComponent* const ai = ai_of(m_entity)) m_were_allowed = std::exchange(ai->m1A0, m_attacks_allowed);   // FIX (A): the original reads through null without one
    m_does = Does::kRuns;
    start_to_run();
}

bool CZetaClimbUpWallAction::is_at_foot(float delta) const {
    const Vector3 ahead = turned(turn_by(m_entity->place.angles()), {0, 0, 1});
    const float along = canonical(canonical(canonical(ahead.x * m_look.x) + canonical(ahead.y * m_look.y)) + canonical(ahead.z * m_look.z));
    const float off = std::fabs(canonical(m_foot.x - m_entity->place.place().x));
    return along > 0 && off <= canonical(10.0f + canonical(std::fabs(m_runs_x) * delta));
}

void CZetaClimbUpWallAction::start_to_run() {
    constexpr float kQuarter = 0x1.921fb6p+0f;
    CZetaMovement* const moves = moves_of(m_entity);
    const CZetaAIComponent* const ai = zeta_of(m_entity);
    CAnimationComponent* const animation = m_entity ? animation_of(*m_entity) : nullptr;
    const auto* const its = moves ? dynamic_cast<const CCharClassEnemyMovement*>(moves->settings) : nullptr;
    if (!ai || !animation || !its) return;           // FIX (A): but for its entity the original reads through null
    m_from = m_entity->place.place();
    const auto& rows = m_entity->place.matrix().rows;
    const Vector3 angles{0, rows[0][2] > 0 ? kQuarter : -kQuarter, 0};
    m_look = moves->look;
    if (const CEntity* const target = target_of(*m_entity)) {
        const float way = canonical(target->place.place().x - m_from.x);
        m_look.x = -float((way > 0) - (way < 0));
    }
    m_look.z = 0;
    const float square = canonical(canonical(canonical(m_look.x * m_look.x) + canonical(m_look.y * m_look.y)) + 0.0f);
    if (std::bit_cast<int32_t>(square) > 0x34000000) {
        const float length = canonical(std::sqrt(square));
        m_look = {canonical(m_look.x / length), canonical(m_look.y / length), canonical(0.0f / length)};
    }
    static const StringId kBody("FullBody");
    const WalkingActions walks = its->walking_actions(*m_entity);
    const Action* const front = animation->find_action(kBody, *walks.front, false);
    const Action* const back = animation->find_action(kBody, *walks.back, false);
    m_name = StringId(rows[1][1] > 0 ? "runground2wall" : "runceiling2wall");
    const Action* const climbs = animation->find_action(kBody, m_name, false);
    if (!front || !back || !climbs) {
        m_how = ZetaClimb::kFailed;
        return;
    }
    const Vector3 run = way_of(*animation, *front, angles);
    m_runs_x = front->seconds != 0 ? canonical(run.x * canonical(1.0f / front->seconds)) : 0;
    m_climb_seconds = climbs->seconds, m_climb_way = way_of(*animation, *climbs, angles);
    const float off = canonical(std::fabs(m_climb_way.x) + kFromSurface);
    m_foot = {!(m_look.x < 0) ? canonical(ai->m_arena.most.x - off) : canonical(ai->m_arena.least.x + off), m_from.y, m_from.z};
    m_end = {canonical(m_foot.x + m_climb_way.x), canonical(m_foot.y + m_climb_way.y), canonical(m_from.z + m_climb_way.z)};

    if (is_at_foot(0)) return;
    constexpr float kFar = 300, kAll = 1;
    moves->ask_to_go(&m_look, &m_look, &kAll);
    if (!m_attacks_allowed && canonical(moves->look.x * m_look.x) < 0 && moves->surface_now() == Surface::kFloor &&
        plane::whole(std::fabs(canonical(m_foot.x - m_entity->place.place().x))) >= plane::whole(kFar))
        animation->play(StringId("turn2run"));
}

void CZetaClimbUpWallAction::step_run(float delta) {
    if (m_how != ZetaClimb::kGoesOn || !m_entity) return;
    if (is_at_foot(delta)) {
        m_does = Does::kClimbs;
        return start_to_climb();
    }
    CAINavigationComponent* const navigation = navigation_for(m_entity);
    if (!navigation) return;                         // FIX (A): the original reads through null without one
    m_foot.z = m_entity->place.place().z;
    NavigationOrder order = to_stand(m_foot, 1);
    order.look = m_look;
    navigation->order(order, true);
}

void CZetaClimbUpWallAction::start_to_climb() {
    CAnimationComponent* const animation = animation_of(*m_entity);
    auto* const moves = dynamic_cast<CMovementComponent*>(m_entity->way(Way::kMovement));
    if (!animation || !moves || !animation->play(m_name, -1.0f, kOnlyAfter)) {   // FIX (A): without the parts the original reads through null
        m_how = ZetaClimb::kFailed;
        return;
    }
    const Vector3 at = m_entity->place.place();
    m_end.z = at.z;
    if (const Action* const now = moving_action(*animation)) push_to_end(*moves, at_most_a_fifth(now->seconds), m_climb_seconds, m_climb_way, at, m_end);   // FIX (A): the same
    listen_to(animation);
}

BehaviorStatus CZetaClimbUpWallAction::run(float delta) {
    if (m_does == Does::kRuns) step_run(delta);
    if (m_does == Does::kClimbs && m_how == ZetaClimb::kGoesOn && m_entity) m_how = look_at_action(*m_entity, m_name);
    return status_of(m_how);
}

BehaviorStatus CZetaClimbUpWallAction::abort() { return m_does == Does::kClimbs && m_how == ZetaClimb::kGoesOn ? BehaviorStatus::kAborting : BehaviorStatus::kAborted; }

void CZetaClimbUpWallAction::ends(BehaviorStatus) {
    listen_to(nullptr);
    if (CAIComponent* const ai = ai_of(m_entity)) ai->m1A0 = m_were_allowed;
    m_does = Does::kNothing;
}

// Its tree goes on at once.
bool CZetaClimbUpWallAction::action_ended(const Action& ended) {
    if (!(ended.name == m_name)) return false;
    m_listened.clear();
    m_how = ZetaClimb::kDone;
    m_tree->step(0);
    return false;
}

void CZetaClimbDownWallAction::listen_to(CAnimationComponent* animation) { listen(m_listened, animation, *this); }

void CZetaClimbDownWallAction::begin() {
    m_how = ZetaClimb::kGoesOn;
    m_does = Does::kClimbs;
    start();
}

void CZetaClimbDownWallAction::start() {
    const CZetaAIComponent* const ai = zeta_of(m_entity);
    CAnimationComponent* const animation = m_entity ? animation_of(*m_entity) : nullptr;
    auto* const moves = m_entity ? dynamic_cast<CMovementComponent*>(m_entity->way(Way::kMovement)) : nullptr;
    if (!ai || !animation || !moves) return;         // FIX (A): but for its entity the original reads through null
    const bool is_upright = m_entity->place.matrix().rows[1][2] > 0;
    m_name = StringId(is_upright ? "runwall2ceiling" : "runwall2ground");
    if (!animation->play(m_name)) {
        m_how = ZetaClimb::kFailed;
        return;
    }
    if (const Action* const now = moving_action(*animation)) {
        const Vector3 way = way_of(*animation, *now, m_entity->place.angles()), at = m_entity->place.place();
        const float y = is_upright ? canonical(ai->m_arena.most.y - kFromSurface) : canonical(ai->m_arena.least.y + kFromSurface);
        push_to_end(*moves, at_most_a_fifth(now->seconds), now->seconds, way, at, {canonical(at.x + way.x), y, canonical(at.z + way.z)});
    }
    listen_to(animation);
}

BehaviorStatus CZetaClimbDownWallAction::run(float) {
    if (m_does == Does::kClimbs && m_how == ZetaClimb::kGoesOn && m_entity) m_how = look_at_action(*m_entity, m_name);
    return status_of(m_how);
}

void CZetaClimbDownWallAction::goes_on_ahead() const {
    CAINavigationComponent* const navigation = navigation_for(m_entity);
    const auto* const moves = m_entity ? dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement)) : nullptr;
    if (!navigation || !moves) return;
    Vector3 place = m_entity->place.place();
    place.x = canonical(place.x + canonical(moves->look.x * 200.0f));
    NavigationOrder order = to_stand(place, 1);
    order.look = moves->look;
    navigation->order(order, true);
}

BehaviorStatus CZetaClimbDownWallAction::abort() {
    if (m_does != Does::kClimbs || m_how != ZetaClimb::kGoesOn) return BehaviorStatus::kAborted;
    const CZetaMovement* const moves = moves_of(m_entity);
    if (moves && moves->surface == Surface::kWall) return BehaviorStatus::kAborting;
    listen_to(nullptr);
    m_how = ZetaClimb::kFailed;
    goes_on_ahead();
    return BehaviorStatus::kAborted;
}

void CZetaClimbDownWallAction::ends(BehaviorStatus) {
    listen_to(nullptr);
    m_does = Does::kNothing;
}

bool CZetaClimbDownWallAction::action_ended(const Action& ended) {
    if (!(ended.name == m_name)) return false;
    m_listened.clear();
    m_how = ZetaClimb::kDone;
    goes_on_ahead();
    const CZetaMovement* const moves = moves_of(m_entity);
    CAnimationComponent* const animation = m_entity ? animation_of(*m_entity) : nullptr;
    if (moves && animation) {
        const ActionAsked asked = moves->to_run(true);
        animation->play_named(asked.name, 0, asked.keeps_seconds, asked.frame, asked.only_after);
    }
    m_tree->step(0);
    return false;
}

void CZetaTurnOnWallAction::listen_to(CAnimationComponent* animation) { listen(m_listened, animation, *this); }

void CZetaTurnOnWallAction::begin() {
    m_how = ZetaClimb::kGoesOn;
    m_does = Does::kTurns;
    start();
}

// So that the action which follows, off the wall, ends on the floor or the ceiling.
void CZetaTurnOnWallAction::start() {
    constexpr float kFromIt = 100;
    static const StringId kBody("FullBody");
    const CZetaAIComponent* const ai = zeta_of(m_entity);
    CAnimationComponent* const animation = m_entity ? animation_of(*m_entity) : nullptr;
    CZetaMovement* const moves = moves_of(m_entity);
    if (!ai || !animation || !moves) return;         // FIX (A): but for its entity the original reads through null
    const bool is_upright = m_entity->place.matrix().rows[1][2] > 0;
    m_name = StringId(is_upright ? "turnwallupdown" : "turnwalldownup");
    if (!animation->play(m_name)) {
        m_how = ZetaClimb::kFailed;
        return;
    }
    const Action* const leaves = animation->find_action(kBody, StringId(is_upright ? "runwall2ground" : "runwall2ceiling"), false);
    const Action* const now = animation->action_in("FullBody");
    if (leaves && now) {                             // FIX (A): the same
        const float up = way_of(*animation, *leaves, {0, 0, 0}).z, lies = canonical(m_entity->place.place().y + (is_upright ? -up : up));
        const float off = canonical((is_upright ? canonical(ai->m_arena.least.y + kFromIt) : canonical(ai->m_arena.most.y - kFromIt)) - lies);
        if (!(canonical(off - 0.00001f) <= 0 && canonical(off + 0.00001f) >= 0)) {
            moves->push = {0, canonical(off / now->seconds), 0};
            moves->push_leaves = {1, 1, 1};
            moves->push_seconds = now->seconds;
        }
    }
    listen_to(animation);
}

BehaviorStatus CZetaTurnOnWallAction::run(float) {
    if (m_does == Does::kTurns && m_how == ZetaClimb::kGoesOn && m_entity) m_how = look_at_action(*m_entity, m_name);
    return status_of(m_how);
}

BehaviorStatus CZetaTurnOnWallAction::abort() {
    static const StringId kDown("turnwallupdown"), kUp("turnwalldownup");
    const bool turns = m_how == ZetaClimb::kGoesOn && m_entity && (action_goes_on(*m_entity, kDown) || action_goes_on(*m_entity, kUp));
    return turns ? BehaviorStatus::kAborting : BehaviorStatus::kAborted;
}

void CZetaTurnOnWallAction::ends(BehaviorStatus) {
    listen_to(nullptr);
    m_does = Does::kNothing;
}

bool CZetaTurnOnWallAction::action_ended(const Action& ended) {
    if (!(ended.name == m_name)) return false;
    m_listened.clear();
    m_how = ZetaClimb::kDone;
    m_tree->step(0);
    return false;
}

}  // namespace msr::game
