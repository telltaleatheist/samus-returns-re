#include "game/behavior/path_behaviors.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;

constinit CClass CTurnAction::s_class = a_class<CTurnAction, CBaseAction>("CTurnAction");
constinit CClass CGotoSideAction::s_class = a_class<CGotoSideAction, CGotoAction>("CGotoSideAction");
constinit CClass CSetPathLimitAction::s_class = a_class<CSetPathLimitAction, CBaseAction>("CSetPathLimitAction");
constinit CClass CIsTargetInFront::s_class = a_class<CIsTargetInFront, CBaseCondition>("CIsTargetInFront");
constinit CClass CIsTargetReachableCondition::s_class = a_class<CIsTargetReachableCondition, CBaseCondition>("CIsTargetReachableCondition");
constinit CClass CSetFXAction::s_class = a_class<CSetFXAction, CBaseAction>("CSetFXAction");
constinit CClass CIsTargetOnLeftCondition::s_class = a_class<CIsTargetOnLeftCondition, CBaseCondition>("CIsTargetOnLeftCondition");
constinit CClass CIsNavPathRegenerated::s_class = a_class<CIsNavPathRegenerated, CBaseCondition>("CIsNavPathRegenerated");
constinit CClass CPosOnPathCondition::s_class = a_class<CPosOnPathCondition, CBaseCondition>("CPosOnPathCondition");
constinit CClass CIsTargetInLOSCondition::s_class = a_class<CIsTargetInLOSCondition, CBaseCondition>("CIsTargetInLOSCondition");
constinit CClass CDistanceInPathCondition::s_class = a_class<CDistanceInPathCondition, CBaseCondition>("CDistanceInPathCondition");
constinit CClass CHasSpaceInPathCondition::s_class = a_class<CHasSpaceInPathCondition, CBaseCondition>("CHasSpaceInPathCondition");
constinit CClass CWaitForDistanceAction::s_class = a_class<CWaitForDistanceAction, CBaseAction>("CWaitForDistanceAction");
constinit CClass CIsNewHomeEstablished::s_class = a_class<CIsNewHomeEstablished, CBaseCondition>("CIsNewHomeEstablished");

namespace {
constexpr Choices<Sight>::Choice kSightNames[] = {{"Position", Sight::kPosition}, {"FrontAndBack", Sight::kFrontAndBack}, {"Parabolic", Sight::kParabolic}};
constexpr Choices<Sight> kSights{kSightNames, Sight::kNone};

float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
}  // namespace

void CTurnAction::declare(Declare<CTurnAction>& d) { d.field<&CTurnAction::m_waits>("m_bWait", false); }
void CGotoSideAction::declare(Declare<CGotoSideAction>& d) {
    using C = CGotoSideAction;
    d.field<&C::m_looks_along>("m_bUpdateViewDirection", true);
    d.field<&C::m_side>("m_fDirX", 1.0f);
    d.field<&C::m_side_name>("m_sDirX", "");
    d.field<&C::m_by_path>("m_bUseMoveDir", false);
}
void CSetPathLimitAction::declare(Declare<CSetPathLimitAction>& d) {
    using C = CSetPathLimitAction;
    d.field<&C::m_after>("m_fOffsetClockwise", -1.0f);
    d.field<&C::m_after_name>("m_sOffsetClockwise", "");
    d.field<&C::m_after_place>("m_sOffsetClockwise3", "");
    d.field<&C::m_before>("m_fOffsetCounterclockwise", -1.0f);
    d.field<&C::m_before_name>("m_sOffsetCounterclockwise", "");
    d.field<&C::m_before_place>("m_sOffsetCounterclockwise3", "");
}
void CIsTargetInFront::declare(Declare<CIsTargetInFront>& d) {
    d.field<&CIsTargetInFront::m_by_distance>("m_bUseReachableDist", false);
    d.field<&CIsTargetInFront::m_by_navigation>("m_bUseAINavigation", false);
    d.field<&CIsTargetInFront::m_by_path>("m_bUseNavigablePath", false);
}
void CIsTargetReachableCondition::declare(Declare<CIsTargetReachableCondition>& d) {
    using C = CIsTargetReachableCondition;
    d.field<&C::m_seconds>("m_fMinTime", -1.0f);
    d.field<&C::m_seconds_name>("m_sMinTime", "");
    d.field<&C::m_most_distance>("m_fMaxDist", -1.0f);
    d.field<&C::m_most_distance_name>("m_sMaxDist", "");
    d.field<&C::m_only_ahead>("m_bCheckOnlyFrontSide", false);
    d.field<&C::m_in_front>("m_bCheckIsInFront", false);
    d.field<&C::m_behind>("m_bCheckIsInRear", false);
    d.choice<&C::m_sight, kSights>("m_eLOSMode", "None");
}
void CIsTargetInLOSCondition::declare(Declare<CIsTargetInLOSCondition>& d) {
    using C = CIsTargetInLOSCondition;
    d.choice<&C::m_sight, kSights>("m_eLOSMode", "Position");
    d.field<&C::m_beside>("m_vOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_beside_target>("m_vTargetOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_pieces>("m_uParabolicSteps", 3);
}
void CDistanceInPathCondition::declare(Declare<CDistanceInPathCondition>& d) {
    d.field<&CDistanceInPathCondition::m_place>("m_sTargetName", "");
    d.field<&CDistanceInPathCondition::m_within>("m_fMaxDist", 0.0f);
    d.field<&CDistanceInPathCondition::m_with_rest>("m_bAddDistanceToPoint", false);
}
void CSetFXAction::declare(Declare<CSetFXAction>& d) {
    d.field<&CSetFXAction::m_effect>("m_sFX", "");
    d.field<&CSetFXAction::m_on>("m_bSet", true);
    d.field<&CSetFXAction::m_ends>("m_bEnd", false);
}
void CIsNavPathRegenerated::declare(Declare<CIsNavPathRegenerated>& d) { d.field<&CIsNavPathRegenerated::m_seconds>("m_fTime", 1.0f); }
void CPosOnPathCondition::declare(Declare<CPosOnPathCondition>& d) {
    d.field<&CPosOnPathCondition::m_place>("m_sTargetName", "");
    d.field<&CPosOnPathCondition::m_within>("m_fMaxDist", 0.0f);
}
void CHasSpaceInPathCondition::declare(Declare<CHasSpaceInPathCondition>& d) { d.field<&CHasSpaceInPathCondition::m_needed>("m_fNeededSpace", 0.0f); }
void CWaitForDistanceAction::declare(Declare<CWaitForDistanceAction>& d) {
    d.field<&CWaitForDistanceAction::m_distance>("m_fDistance", 0.0f);
    d.field<&CWaitForDistanceAction::m_distance_name>("m_sDistance", "");
    d.field<&CWaitForDistanceAction::m_at_least_a_step>("m_bWaitTick", false);
}
void CIsNewHomeEstablished::declare(Declare<CIsNewHomeEstablished>& d) {
    d.field<&CIsNewHomeEstablished::m_entity_name>("m_sEntityNameBlc", "");
    d.field<&CIsNewHomeEstablished::m_value>("m_sPropName", "");
}

BehaviorStatus CTurnAction::run(float) {
    CEnemyMovement* const moves = enemy_movement_of(m_entity);
    if (!moves || !m_entity->way(Way::kAnimation)) return kFailed;
    const bool turning = action_has(*m_entity, "Turn");
    if (!m_turns) return m_waits && turning ? kRunning : kSuccess;
    if (turning) return m_waits ? kRunning : kSuccess;
    m_turns = false;
    if (!start_action(*m_entity, "turn180")) return kFailed;
    moves->turn_round();
    return kRunning;
}

void CGotoSideAction::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CGotoSideAction::begin() {
    m_stopped = false;
    m_goes = m_side;
    if (!m_side_name.empty()) find_number(m_entity, m_side_name, &m_goes);
    CEnemyMovement* const moves = enemy_movement_of(m_entity);
    if (!moves) return;
    listen_to(moves);
    if (m_by_path && moves->its && moves->its->along_ground) m_goes = moves->walk.goes_onward() ? 1.0f : -1.0f;
}

BehaviorStatus CGotoSideAction::run(float) {
    constexpr float kFarOff = 500.0f;                // from 0x0027C91C
    CAINavigationComponent* const navigation = m_entity && ai_of(m_entity) ? navigation_of(*m_entity) : nullptr;
    if (m_stopped || !navigation) return kFailed;
    NavigationOrder goes;
    goes.kind = NavigationOrder::Kind::kStand;
    goes.how_much = 1.0f;
    const Vector3 here = m_entity->place.place();
    goes.place = Vector3{canonical(here.x + m_goes * kFarOff), here.y, here.z};
    if (m_looks_along) goes.look = Vector3{m_goes, 0, 0};
    navigation->order(goes, false);
    return kRunning;
}

void CGotoSideAction::ends(BehaviorStatus) {
    if (CAINavigationComponent* const navigation = m_entity && ai_of(m_entity) ? navigation_of(*m_entity) : nullptr) {
        NavigationOrder stand;
        stand.kind = NavigationOrder::Kind::kStand;
        stand.how_much = 0.0f;
        stand.place = m_entity->place.place();
        navigation->order(stand, true);
    }
    listen_to(nullptr);
}

// False when it names something that isn't there.
bool CSetPathLimitAction::limit(float usual, const StringId& number, const StringId& place, float* out) const {
    *out = usual;
    if (!number.empty() && !find_number(m_entity, number, out)) {
        Vector3 its{0, 0, 0};
        if (!find_place(m_entity, place, &its)) return false;
        *out = its.x;
    }
    if (std::bit_cast<uint32_t>(*out) > 0xBF800000) *out = std::fabs(*out);   // below -1, compared as bits
    return true;
}

BehaviorStatus CSetPathLimitAction::run(float) {
    CAIComponent* const ai = ai_of(m_entity);
    if (!ai) return kFailed;
    float after, before;
    if (limit(m_after, m_after_name, m_after_place, &after) && limit(m_before, m_before_name, m_before_place, &before)) ai->limit_path(after, before);
    return kSuccess;
}

bool CIsTargetInFront::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    if (m_by_distance) return ai && ai->path_distance(false, true) >= 0;
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!target) return false;
    const Vector3 here = m_entity->place.place(), way = minus(target->place.place(), here);
    if (m_by_navigation) {
        const CAINavigationComponent* const navigation = navigation_of(*m_entity);
        if (navigation && navigation->mode()) return dot(way, minus(navigation->mode()->m_place, here)) >= 0;
    }
    const CEnemyMovement* const moves = enemy_movement_of(m_entity);
    if (!moves || !ai) return false;
    const GroundWalk& walk = moves->walk;
    if (m_by_path && !ai->m_path.m_closed && ai->m_target_side >= 0 && walk.m_line != ai->m_target_side) return (walk.m_line < ai->m_target_side) == walk.goes_onward();
    if (!moves->its || !moves->its->along_ground) return false;
    if (ai->m_path.m_points.empty()) return true;
    const GroundPath::Line line = ai->m_path.line(uint32_t(walk.m_line));
    return walk.m_onward == (plane::dot(plane::minus(line.to, line.from), plane::xy(way)) >= 0);
}

bool CIsTargetReachableCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    float seconds = m_seconds, most = m_most_distance;
    if (!ai || (!m_seconds_name.empty() && !find_number(m_entity, m_seconds_name, &seconds))) return false;
    if (!m_most_distance_name.empty() && !find_number(m_entity, m_most_distance_name, &most)) return false;
    if (seconds < 0 ? !ai->m_reached : (ai->m_reached ? ai->m_reached_for : 0.0f) < seconds) return false;
    if (ai->m_path_is_limited && ai->m_path.lines() > 0 && most != -1.0f && !(std::fabs(ai->path_distance(m_only_ahead, false)) <= most)) return false;
    if (m_in_front || m_behind) {
        const float away = ai->path_distance(false, true);
        if ((m_in_front && away < 0) || (m_behind && away > 0)) return false;
    }
    return m_sight == Sight::kNone || ai->sees(m_sight);
}

void CSetFXAction::begin() {
    auto* const effects = m_entity ? dynamic_cast<CFXComponent*>(m_entity->way(Way::kFX)) : nullptr;
    m_done = effects && effects->effect(m_effect);
    if (m_done) effects->enable(m_effect, m_on, false);
}

BehaviorStatus CSetFXAction::run(float) { return !m_done ? kFailed : m_ends ? kSuccess : kRunning; }

bool CIsTargetOnLeftCondition::holds() const {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    return target && canonical(target->place.place().x - m_entity->place.place().x) < 0;
}

bool CIsNavPathRegenerated::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->m1B8 != -1.0f && m_seconds > ai->m1B8;
}

bool CPosOnPathCondition::holds() const {
    Vector3 place{0, 0, 0};
    const CAIComponent* const ai = ai_of(m_entity);
    if (m_place.empty() || !find_place(m_entity, m_place, &place) || !ai) return false;
    for (uint32_t i = 0; i < ai->m_path.lines(); ++i) {
        const GroundPath::Line line = ai->m_path.line(i);
        const Vector2 way = plane::over_length(plane::minus(plane::xy(place), line.from));
        if (plane::dot(plane::left_of(plane::minus(line.to, line.from)), way) > 0 && line.from.x <= place.x && line.to.x >= place.x) return true;
    }
    return false;
}

bool CIsNewHomeEstablished::is_good(const CEntity& whose) const {
    constexpr int32_t kAlike = 0x3F733333;           // 0.95, compared as whole numbers; from 0x005A58D0
    const CAIComponent* const ai = ai_of(&whose);
    const CEnemyMovement* const moves = enemy_movement_of(&whose);
    if (!ai || !moves) return false;                 // FIX (A): without a movement the original reads through null
    const GroundPath& path = ai->m_path;
    Vector2 at{0, 0};
    float nearest = 0x1.fffffep127f;
    int32_t here = -1;
    for (uint32_t i = 0; i < path.lines(); ++i) {
        Vector2 there{0, 0};
        const float far = path.distance(i, plane::xy(m_entity->place.place()), &there);
        if (far < nearest) nearest = far, here = int32_t(i), at = there;
    }
    const auto is_block = [&path](uint32_t number) { return path.m_points.begin()[number].of == GroundPath::Of::kBlock; };
    if (here < 0 || is_block(uint32_t(here))) return false;
    const GroundPath::Line line = path.line(uint32_t(here));
    const float half = moves->half_side(), enough = canonical(half * half);
    const auto normal = [](const GroundPath::Line& its) { return plane::left_of(plane::minus(its.to, its.from)); };
    const auto goes_on = [&](bool onward) {
        const uint32_t other = path.next(uint32_t(here), onward);
        return !is_block(other) && plane::whole(plane::dot(normal(line), normal(path.line(other)))) >= kAlike;
    };
    const auto is_near = [&](const Vector2& corner) { const Vector2 way = plane::minus(corner, at); return plane::dot(way, way) < enough; };
    return (!is_near(line.from) || goes_on(false)) && (!is_near(line.to) || goes_on(true));
}

bool CIsNewHomeEstablished::holds() const {
    const CEntity* whose = nullptr;
    String name;
    if (!m_entity_name.empty() && find_text(m_entity, m_entity_name, &name)) whose = game_entities().find(StringId(name.c_str()), EntityLists::kAsScripts);
    if (!whose) whose = m_entity;
    if (!whose || !is_good(*whose)) return false;
    if (CAIComponent* const ai = ai_of(m_entity)) ai->m_values.set(CAIComponent::section(), m_value, whose->place.place());
    return true;
}

bool CIsTargetInLOSCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->sees(m_sight, {m_pieces, plane::xy(m_beside), plane::xy(m_beside_target)});
}

bool CDistanceInPathCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    Vector3 place{0, 0, 0};
    if (m_place.empty() || !find_place(m_entity, m_place, &place) || !ai || ai->m_path.lines() == 0) return false;
    const Vector2 there = plane::xy(place);
    float nearest = 0x1.fffffep127f;
    Vector2 on_path{0, 0};
    for (uint32_t i = 0; i < ai->m_path.lines(); ++i) {
        Vector2 at{0, 0};
        const float far = ai->m_path.distance(i, there, &at);
        if (far < nearest) nearest = far, on_path = at;
    }
    float far = ai->path_distance_to(on_path, true, true);
    if (m_with_rest) far = canonical(far + nearest);
    return far < m_within;
}
// The lines after the first are counted onward in any case, all round, also for one that goes back: that one's way ends only once the count is at the path's beginning, where it is in fact all round. In 0x005A07C0
// The original has another way for one that doesn't keep to its path, by its place and not its foot; the one that asks, a Tsumuri, does. FIX (A): without a line the original reads what isn't there.
bool CHasSpaceInPathCondition::holds() const {
    const CEnemyMovement* const moves = enemy_movement_of(m_entity);
    const CAIComponent* const ai = ai_of(m_entity);
    if (!moves || !ai) return false;
    const GroundPath& path = ai->m_path;
    if (path.m_closed) return true;
    float share;
    Vector2 at{0, 0};
    const int32_t begins = path.nearest(moves->walk.m_at, &share, &at);
    if (begins < 0) return false;
    const bool onward = moves->walk.goes_onward();
    const uint32_t last = path.lines() - 1;
    uint32_t number = uint32_t(begins);
    const GroundPath::Line line = path.line(number);
    const Vector2 way = plane::minus(onward ? line.to : line.from, at);
    float lacks = canonical(m_needed - canonical(std::sqrt(plane::dot(way, way))));
    while (!(lacks <= 0)) {
        if (number == (onward ? last : 0)) return false;
        number = number == last ? 0 : number + 1;
        lacks = canonical(lacks - path.length(number));
    }
    return true;
}

void CWaitForDistanceAction::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CWaitForDistanceAction::begin() {
    m_last = m_entity->place.place();
    m_left = m_distance;
    if (!m_distance_name.empty()) find_number(m_entity, m_distance_name, &m_left);
    m_first = m_at_least_a_step;
    if (CEnemyMovement* const moves = enemy_movement_of(m_entity)) listen_to(moves);
}

void CWaitForDistanceAction::ends(BehaviorStatus) {
    if (enemy_movement_of(m_entity)) listen_to(nullptr);
}

BehaviorStatus CWaitForDistanceAction::run(float) {
    const Vector3 here = m_entity->place.place(), way = minus(here, m_last);
    m_left = canonical(m_left - canonical(std::sqrt(dot(way, way))));
    if (!(0 <= m_left) && !m_first) return kSuccess;
    m_first = false;
    m_last = here;
    return kRunning;
}

}  // namespace msr::game
