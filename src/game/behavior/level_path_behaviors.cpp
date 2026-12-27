#include "game/behavior/level_path_behaviors.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/screen_point.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/level_shapes.h"
#include "game/world/scenario.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;

constinit CClass CSpeedModifierAction::s_class = a_class<CSpeedModifierAction, CBaseAction>("CSpeedModifierAction");
constinit CClass CRotateToPlayer::s_class = a_class<CRotateToPlayer, CBaseAction>("CRotateToPlayer");
constinit CClass CIsTargetUnderPathCondition::s_class = a_class<CIsTargetUnderPathCondition, CBaseCondition>("CIsTargetUnderPathCondition");
constinit CClass CGotoFarthestPathSideFromPlayer::s_class = a_class<CGotoFarthestPathSideFromPlayer, CGotoAction>("CGotoFarthestPathSideFromPlayer");
constinit CClass CFollowInPathAction::s_class = a_class<CFollowInPathAction, CGotoAction>("CFollowInPathAction");

namespace {
using Side = CIsTargetUnderPathCondition::Side;
constexpr Choices<Side>::Choice kSideNames[] = {{"Below", Side::kBelow}, {"Above", Side::kAbove}, {"Both", Side::kBoth}};
constexpr Choices<Side> kSides{kSideNames, Side::kNone};

using Along = WithinOrder::Along;
constexpr Choices<Along>::Choice kAlongNames[] = {{"HorizontalOrientation", Along::kAcross}, {"VerticalOrientation", Along::kUpAndDown}, {"HeuristicOrientation", Along::kAsItLies}};
constexpr Choices<Along> kAlongs{kAlongNames, Along::kNone};

Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float distance_2(const Vector3& a, const Vector3& b) {
    const Vector3 way{canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)};
    return canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z));
}
float side(float way) { return way > 0 ? 1.0f : way < 0 ? -1.0f : 0.0f; }

const CEntity* target_for(const CEntity* entity) { return entity ? target_of(*entity) : nullptr; }
CAINavigationComponent* navigation_for(const CEntity* entity) { return ai_of(entity) ? navigation_of(*entity) : nullptr; }

// The path that its AI would choose, if it has a line with places.
const std::vector<Vector3>* line_for(const CEntity* entity) {
    const CAIComponent* const ai = ai_of(entity);
    const LevelPath* const path = ai ? ai->choose_path() : nullptr;
    return path && !path->lines.empty() && !path->lines[0].empty() ? &path->lines[0] : nullptr;
}

NavigationOrder order_to(const Vector3& place, float how_much) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = how_much;
    order.place = place;
    return order;
}

NavigationOrder order_within(float how_much, bool to_place) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kWithinPath;
    order.how_much = how_much;
    order.within.to_place = to_place;
    return order;
}
}  // namespace

void CSpeedModifierAction::declare(Declare<CSpeedModifierAction>& d) { d.field<&CSpeedModifierAction::m_speed>("m_fSpeedModifier", 1.0f); }
void CRotateToPlayer::declare(Declare<CRotateToPlayer>& d) { d.field<&CRotateToPlayer::m_goes_on>("m_bKeepRunning", true); }
void CIsTargetUnderPathCondition::declare(Declare<CIsTargetUnderPathCondition>& d) {
    using C = CIsTargetUnderPathCondition;
    d.choice<&C::m_side, kSides>("m_eCheckDirection", "Below");
    d.field<&C::m_on_screen>("m_bDestinationInFrustum", false);
    d.field<&C::m_wider>("m_fXOffset", 0.0f);
    d.field<&C::m_higher>("m_fYOffset", 0.0f);
}
void CGotoFarthestPathSideFromPlayer::declare(Declare<CGotoFarthestPathSideFromPlayer>& d) {
    using C = CGotoFarthestPathSideFromPlayer;
    d.field<&C::m_looks>("m_bUpdateViewDirection", true);
    d.field<&C::m_looks_to_player>("m_bLookToPlayer", false);
    d.field<&C::m_there_within>("m_fArriveDist", 25.0f);
    d.field<&C::m_offset>("m_vOffset", {0, 0, 0});
    d.field<&C::m_offset_name>("m_sOffset", "");
    d.field<&C::m_speed>("m_fSpeed", 1.0f);
    d.field<&C::m_speed_name>("m_sSpeed", "");
}
void CFollowInPathAction::declare(Declare<CFollowInPathAction>& d) {
    using C = CFollowInPathAction;
    d.field<&C::m_change_after>("m_fTimeToChangePath", 10.0f);
    d.field<&C::m_type>("m_sPathType", "Loop");
    d.field<&C::m_speed>("m_fSpeedModifier", 1.0f);
    d.field<&C::m_action>("m_sAnimAction", "");
    d.field<&C::m_goes_to_last>("m_bGoToLastTargetPosWhenAbort", false);
    d.field<&C::m_brakes_at>("m_fBrakeDistance", -1.0f);
    d.choice<&C::m_along, kAlongs>("m_eForceOrientation", "HorizontalOrientation");
}

void CSpeedModifierAction::begin() {
    if (CAIComponent* const ai = ai_of(m_entity)) ai->m_speed_factor = m_speed;
}

BehaviorStatus CRotateToPlayer::run(float) {
    constexpr float kHalfPi = std::numbers::pi_v<float> / 2;
    const CEnemyMovement* const moves = enemy_movement_of(m_entity);
    const CCharClassEnemyMovement* const its = moves ? moves->its : nullptr;
    const CEntity* const target = target_for(m_entity);
    if (its && its->turns_as_it_moves && target) {   // FIX (A): without a target the original reads through null
        const Vector3 there = target->place.place(), here = m_entity->place.place();
        const float far = canonical(std::sqrt(distance_2(there, here)));
        float share = 0;
        if (its->full_speed_to_turn <= far) share = 1.0f;
        else if (its->least_speed_to_turn <= far) share = canonical(canonical(far - its->least_speed_to_turn) / canonical(its->full_speed_to_turn - its->least_speed_to_turn));
        const float to = side(canonical(there.x - here.x)), x = m_entity->place.angles().x;
        m_entity->place.take_angles({x, canonical(kHalfPi + canonical(to * canonical(share * its->most_turn_y))), -canonical(canonical(share * its->most_turn_z) * to)});
        m_entity->was_turned = true;
    }
    return m_goes_on ? kRunning : kSuccess;
}

bool CIsTargetUnderPathCondition::sees_from(float x, float y) const {
    const CEntity* const target = target_for(m_entity);
    const CEnemyMovement* const moves = enemy_movement_of(m_entity);
    if (!target || !moves || !g_level_shapes) return false;
    const Vector2 from{x, y}, to = plane::xy(target->place.place());
    return !g_level_shapes->m_space.test_line(moves->stopping, {from, to, plane::minus(to, from)}, nullptr);
}

bool CIsTargetUnderPathCondition::holds() const {
    constexpr float kMost = 0x1.fffffep127f;
    const CEntity* const target = target_for(m_entity);
    const std::vector<Vector3>* const line = line_for(m_entity);
    if (!line || !target) return false;              // FIX (A): without a target the original reads through null
    const float x = target->place.place().x, y = target->place.place().y;
    Bounds2 box{{kMost, kMost}, {-kMost, -kMost}};
    Vector2 last{0, 0};
    float over = 0;                                  // how high the path is there
    bool found = false;
    for (size_t i = 0; i < line->size(); ++i) {
        const Vector3& at = (*line)[i];
        if (i > 0 && !found && ((x >= last.x && x < at.x) || (x >= at.x && x < last.x))) {
            found = true;
            over = canonical(canonical(canonical(canonical(at.y - last.y) * canonical(x - last.x)) / canonical(at.x - last.x)) + last.y);
        }
        if (crt::ge_or_nan(box.least.x, at.x)) box.least.x = at.x;
        if (crt::le_or_nan(box.most.x, at.x)) box.most.x = at.x;
        if (crt::ge_or_nan(box.least.y, at.y)) box.least.y = at.y;
        if (crt::le_or_nan(box.most.y, at.y)) box.most.y = at.y;
        last = {at.x, at.y};
    }
    if (!(canonical(box.least.x - m_wider) <= x && x <= canonical(m_wider + box.most.x))) return false;
    if (m_side == Side::kBelow && !(y <= canonical(m_higher + box.most.y))) return false;
    if (m_side == Side::kAbove && !(y >= canonical(box.least.y - m_higher))) return false;
    if (found && !sees_from(x, over)) return false;  // past the ends of the path nothing is asked
    if (!m_on_screen) return true;
    Vector2 from{(*line)[0].x, (*line)[0].y};
    for (size_t i = 1; i < line->size(); ++i) {
        const Vector3& to = (*line)[i];
        const float share = canonical(canonical(x - from.x) / canonical(to.x - from.x));
        if (share >= 0 && plane::whole(share) <= plane::kOne) return is_on_screen({x, canonical(from.y + canonical(share * canonical(to.y - from.y))), 0.0f});
        from = {to.x, to.y};
    }
    return false;
}

void CGotoFarthestPathSideFromPlayer::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CGotoFarthestPathSideFromPlayer::begin() {
    m_stopped = false;
    if (CEnemyMovement* const moves = enemy_movement_of(m_entity)) listen_to(moves);
    const std::vector<Vector3>* const line = line_for(m_entity);
    const CEntity* const target = target_for(m_entity);
    if (!line || !target) return;                    // FIX (A): without a target the original reads through null
    const Vector3 hers = target->place.place(), &first = line->front(), &last = line->back();
    m_goal = plus(distance_2(hers, first) > distance_2(hers, last) ? first : last, m_offset);
    if (m_offset_name.empty()) return;
    Vector3 more{0, 0, 0};
    find_place(m_entity, m_offset_name, &more);
    m_goal = plus(m_goal, more);
}

BehaviorStatus CGotoFarthestPathSideFromPlayer::run(float) {
    CAINavigationComponent* const navigation = navigation_for(m_entity);
    if (m_stopped || !navigation) return kFailed;
    const Vector3 here = m_entity->place.place();
    float to = 1.0f;
    if (!m_looks_to_player) {
        if (crt::le_or_nan(m_goal.x, here.x)) to = -1.0f;
    } else if (const CEntity* const target = target_of(*m_entity)) {
        to = side(canonical(target->place.place().x - here.x));
    }
    float speed = m_speed;
    if (!m_speed_name.empty()) find_number(m_entity, m_speed_name, &speed);
    NavigationOrder order = order_to(m_goal, speed);
    if (m_looks) order.look = Vector3{to, 0, 0};
    navigation->order(order, true);
    const Vector3 now = m_entity->place.place();
    return distance_2({m_goal.x, m_goal.y, 0}, {now.x, now.y, 0}) < canonical(m_there_within * m_there_within) ? kSuccess : kRunning;
}

// It is to stand where its target is, which with no speed moves nothing.
void CGotoFarthestPathSideFromPlayer::ends(BehaviorStatus) {
    const CEntity* const target = target_for(m_entity);
    if (CAINavigationComponent* const navigation = navigation_for(m_entity); target && navigation) navigation->order(order_to(target->place.place(), 0), true);
    if (enemy_movement_of(m_entity)) listen_to(nullptr);
}

// FIX (A): without a target the original reads through null; here the goal stays.
void CFollowInPathAction::aim() {
    const CEntity* const target = target_of(*m_entity);
    if (!target) return;
    const Vector3 there = target->place.place(), here = m_entity->place.place();
    m_goal = m_across ? Vector3{there.x, here.y, there.z} : Vector3{here.x, there.y, there.z};
}

float CFollowInPathAction::to_goal(const Vector3& from) const { return std::fabs(canonical(m_across ? canonical(m_goal.x - from.x) : canonical(m_goal.y - from.y))); }

void CFollowInPathAction::take(const LevelPath& path) {
    m_across = m_along == Along::kAcross;
    if (m_across || m_along == Along::kUpAndDown || path.lines.empty()) return;   // FIX (A): without a line the original reads past its lines
    const Bounds3 box = path.bounds(0);
    m_across = canonical(box.most.x - box.least.x) >= canonical(box.most.y - box.least.y);
}

// The share of its speed changes with what it is a share of, so it goes on as fast as it did.
void CFollowInPathAction::begin() {
    m_by_brake = canonical(1.0f / m_brakes_at);
    CAIComponent* const ai = ai_of(m_entity);
    if (!ai) return;
    const auto* const movement = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    m_share = canonical(canonical((movement ? movement->how_much : 0.0f) * ai->m_speed_factor) / m_speed);   // FIX (A): 0 without a movement, where the original reads through null
    ai->m_speed_factor = m_speed;
    m_path = nullptr;
    m_time = 0;
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (!navigation) return;
    m_path = ai->choose_path();
    if (!m_path) return;
    aim();                                           // by how its last path went
    NavigationOrder order = order_within(m_share, false);
    order.within.path = m_path;
    order.within.along = m_along;
    navigation->order(order, true);
    start_action(*m_entity, m_action.c_str(), kOnlyAfter);
    take(*m_path);
}

BehaviorStatus CFollowInPathAction::run(float delta) {
    if (!m_path) return kRunning;
    aim();
    const float far = to_goal(m_entity->place.place());
    const float share = m_brakes_at > 0 && m_brakes_at > far ? canonical(canonical(m_share * m_by_brake) * far) : canonical(m_share + delta);
    m_share = share <= 0 ? 0.0f : share >= 1.0f ? 1.0f : share;
    const CAIComponent* const ai = ai_of(m_entity);
    CAINavigationComponent* const navigation = ai ? navigation_of(*m_entity) : nullptr;
    if (navigation) navigation->order(order_within(m_share, false), false);
    m_time = canonical(m_time + delta);
    if (!ai || (ai->target_is_over(*m_path) && !(m_time >= m_change_after))) return kRunning;
    const LevelPath* const better = ai->choose_path();
    if (!better || better == m_path) return kRunning;
    m_path = better;
    m_time = 0;
    NavigationOrder order = order_within(m_share, false);
    order.within.path = m_path;
    order.within.along = m_along;
    if (navigation) navigation->order(order, false);   // FIX (A): without one the original reads through null
    take(*m_path);
    return kRunning;
}

bool CFollowInPathAction::target_is_over() const {
    constexpr float kMost = 0x1.fffffep127f;
    const CEntity* const target = target_for(m_entity);
    const std::vector<Vector3>* const line = line_for(m_entity);
    if (!line || !target) return false;              // FIX (A): without a target the original reads through null
    float least = kMost, most = -kMost;
    for (const Vector3& at : *line) {
        if (crt::ge_or_nan(least, at.x)) least = at.x;
        if (crt::le_or_nan(most, at.x)) most = at.x;
    }
    const float x = target->place.place().x;
    return least <= x && most >= x;
}

// FIX (A): when it never had a path the original goes on with a name that is none; here it is over.
BehaviorStatus CFollowInPathAction::abort() {
    constexpr int32_t kFar = 0x42480000;             // 50, compared as whole numbers; from 0x00284178
    const CAIComponent* const ai = ai_of(m_entity);
    CAINavigationComponent* const navigation = ai ? navigation_of(*m_entity) : nullptr;
    if (!m_goes_to_last || (ai && (ai->m_ignored || ai->shown_placeholder())) || target_is_over() || !m_path || !navigation) return kAborted;
    NavigationOrder order = order_within(1.0f, true);
    order.within.path = m_path;
    order.within.place = m_goal;
    navigation->order(order, true);
    const CEntity* const target = target_of(*m_entity);
    if (!target || plane::whole(to_goal(m_entity->place.place())) <= kFar) return kAborted;   // FIX (A): without a target the original reads through null
    const Vector3 there = target->place.place(), here = m_entity->place.place();
    return plane::whole(std::fabs(canonical(m_across ? there.x - here.x : there.y - here.y))) > kFar ? kAborting : kAborted;
}

void CFollowInPathAction::ends(BehaviorStatus) {
    static constexpr const char* kLeft[] = {"bumped", "end", "frozen", "death", "push"};   // what has these in its name isn't cut short
    CAIComponent* const ai = ai_of(m_entity);
    if (!ai) return;
    ai->m_speed_factor = 1.0f;
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (!navigation) return;
    m_goal = m_entity->place.place();
    NavigationOrder stand = order_to(m_goal, 0);
    stand.look = Vector3{crt::le_or_nan(m_entity->place.angles().y, 0) ? -1.0f : 1.0f, 0, 0};
    navigation->order(stand, true);
    const CAnimationComponent* const plays = animation_of(*m_entity);
    if (!plays) return;                              // FIX (A): the original reads through null
    if (plays->m_tree && std::ranges::any_of(kLeft, [&](const char* each) { return plays->m_tree->plays(each, false); })) return;
    start_action(*m_entity, "relax", kOnlyAfter);
}

}  // namespace msr::game
