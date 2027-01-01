#include "game/behavior/behaviors.h"

#include <bit>
#include <cmath>
#include <optional>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/node_values.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/attack_turns.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/interpolation_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;

constinit CClass CIsDead::s_class = a_class<CIsDead, CBaseCondition>("CIsDead");
constinit CClass CIsElectrified::s_class = a_class<CIsElectrified, CBaseCondition>("CIsElectrified");
constinit CClass CIsFrozen::s_class = a_class<CIsFrozen, CBaseCondition>("CIsFrozen");
constinit CClass CSetAnimAction::s_class = a_class<CSetAnimAction, CBaseAction>("CSetAnimAction");
constinit CClass CSetWantsEnabledAction::s_class = a_class<CSetWantsEnabledAction, CBaseAction>("CSetWantsEnabledAction");
constinit CClass CSetAnimationForImpact::s_class = a_class<CSetAnimationForImpact, CBaseAction>("CSetAnimationForImpact");
constinit CClass CIsAIIgnored::s_class = a_class<CIsAIIgnored, CBaseCondition>("CIsAIIgnored");
constinit CClass CCurrentActionCondition::s_class = a_class<CCurrentActionCondition, CBaseCondition>("CCurrentActionCondition");
constinit CClass CHasTrackAtCondition::s_class = a_class<CHasTrackAtCondition, CBaseCondition>("CHasTrackAtCondition");
constinit CClass CCanAttackCondition::s_class = a_class<CCanAttackCondition, CBaseCondition>("CCanAttackCondition");
constinit CClass CBaseAction::s_class = an_abstract_class<CBaseAction, CBehavior>("CBaseAction");
constinit CClass CIdleAction::s_class = a_class<CIdleAction, CBaseAction>("CIdleAction");
constinit CClass CDoNothingAction::s_class = a_class<CDoNothingAction, CBaseAction>("CDoNothingAction");
constinit CClass CWaitAction::s_class = a_class<CWaitAction, CBaseAction>("CWaitAction");
constinit CClass CWaitRandomAction::s_class = a_class<CWaitRandomAction, CWaitAction>("CWaitRandomAction");
constinit CClass CSetEndAnimAction::s_class = an_abstract_class<CSetEndAnimAction, CBaseAction>("CSetEndAnimAction");
constinit CClass CSetCrazyEndAnimAction::s_class = a_class<CSetCrazyEndAnimAction, CSetEndAnimAction>("CSetCrazyEndAnimAction");
constinit CClass CSetElectrifiedEndAnimAction::s_class = a_class<CSetElectrifiedEndAnimAction, CSetEndAnimAction>("CSetElectrifiedEndAnimAction");
constinit CClass CAttackAction::s_class = a_class<CAttackAction, CBaseAction>("CAttackAction");
constinit CClass CGotoAction::s_class = an_abstract_class<CGotoAction, CBaseAction>("CGotoAction");
constinit CClass CFollowPathAction::s_class = a_class<CFollowPathAction, CGotoAction>("CFollowPathAction");
constinit CClass CPatrolBlcPosAction::s_class = a_class<CPatrolBlcPosAction, CGotoAction>("CPatrolBlcPosAction");
constinit CClass CStorePosInBlcAction::s_class = a_class<CStorePosInBlcAction, CBaseAction>("CStorePosInBlcAction");
constinit CClass CWasImpacted::s_class = a_class<CWasImpacted, CBaseCondition>("CWasImpacted");
constinit CClass CTurnWhenImpacted::s_class = a_class<CTurnWhenImpacted, CBaseAction>("CTurnWhenImpacted");
constinit CClass CCheckDamageAndTurnAction::s_class = a_class<CCheckDamageAndTurnAction, CBaseAction>("CCheckDamageAndTurnAction");
constinit CClass CCheckCancelAttackOrderAction::s_class = a_class<CCheckCancelAttackOrderAction, CBaseAction>("CCheckCancelAttackOrderAction");

namespace {
constexpr Choices<CFollowPathAction::PathType>::Choice kPathTypeNames[] = {
    {"Once", CFollowPathAction::PathType::kOnce}, {"PingPong", CFollowPathAction::PathType::kPingPong}, {"Loop", CFollowPathAction::PathType::kLoop},
};
constexpr Choices<CFollowPathAction::PathType> kPathTypes{kPathTypeNames, CFollowPathAction::PathType::kNone, true};

CAIAttackComponent* attacks_of(const CEntity* entity) { return entity ? dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack)) : nullptr; }

// Its AI's attack of that name; without a name the one that the AI chose.
CAttack* find_attack(CAIComponent* ai, const String& name) { return !ai ? nullptr : name.length() ? ai->attack_named(name) : ai->m_chosen; }

// By the side that it looks to.
bool is_behind(CEntity& own, const CEntity& target) {
    const float angle = own.place.angles().y, here = own.place.place().x, there = target.place.place().x;
    return (angle > 0 && here > there) || (angle < 0 && here < there);
}

// It turns round, by an action or without one at once. Whether that action plays now. In 0x00281240, 0x00293BA0
bool turn_round(CEntity& own, CEnemyMovement& moves) {
    if (moves.turn_round()) return action_has(own, "Turn");
    const Vector3 angles = own.place.angles();
    own.place.take_angles({angles.x, -angles.y, angles.z});
    own.was_turned = true;
    return false;
}
}  // namespace

void CIsDead::declare(Declare<CIsDead>&) {}
void CIsElectrified::declare(Declare<CIsElectrified>&) {}
void CIsFrozen::declare(Declare<CIsFrozen>&) {}
void CIsAIIgnored::declare(Declare<CIsAIIgnored>&) {}
void CCurrentActionCondition::declare(Declare<CCurrentActionCondition>& d) { d.field<&CCurrentActionCondition::m_action>("m_sAction", ""); }
void CHasTrackAtCondition::declare(Declare<CHasTrackAtCondition>& d) { d.field<&CHasTrackAtCondition::m_tag>("m_sTrack", ""); }
void CCanAttackCondition::declare(Declare<CCanAttackCondition>& d) {
    d.field<&CCanAttackCondition::m_attack>("m_sAttack", "");
    d.field<&CCanAttackCondition::m_minds_turn>("m_bCheckRotation", true);
    d.field<&CCanAttackCondition::m_any_distance>("m_bIgnoreDistance", false);
    d.field<&CCanAttackCondition::m_takes_other>("m_bUseSuitableAttack", false);
}
void CBaseAction::declare(Declare<CBaseAction>&) {}
void CDoNothingAction::declare(Declare<CDoNothingAction>& d) {
    d.field<&CDoNothingAction::m_waits>("m_bWait", true);
    d.field<&CDoNothingAction::m_waits_forever>("m_bWaitForever", false);
}
void CIdleAction::declare(Declare<CIdleAction>& d) { d.field<&CIdleAction::m_looks_at_target>("m_bUpdateViewDirection", true); }
void CWaitAction::declare(Declare<CWaitAction>& d) {
    d.field<&CWaitAction::m_seconds>("m_fTime", 1.0f);
    d.field<&CWaitAction::m_seconds_name>("m_sTime", "");
    d.field<&CWaitAction::m_at_least_a_step>("m_bWaitTick", false);
}
void CWaitRandomAction::declare(Declare<CWaitRandomAction>& d) { d.field<&CWaitRandomAction::m_by>("m_fRandomOffset", 1.0f); }
void CSetAnimAction::declare(Declare<CSetAnimAction>& d) {
    using C = CSetAnimAction;
    d.field<&C::m_action>("m_sAnim", "");
    d.field<&C::m_action_name>("m_sAnimProp", "");
    d.field<&C::m_forced>("m_bForce", false);
    d.field<&C::m_updates_model>("m_bUpdateModel", false);
    d.field<&C::m_waits_for_end>("m_bWaitAnimEnd", false);
    d.field<&C::m_waits_if_frozen>("m_bWaitIfFrozen", true);
    d.field<&C::m_goes_on_from>("m_bSyncWithCurrent", false);
    d.field<&C::m_least_suffix>("m_iMinRandSuffix", -1);
    d.field<&C::m_most_suffix>("m_iMaxRandSuffix", -1);
}
void CSetWantsEnabledAction::declare(Declare<CSetWantsEnabledAction>& d) {
    d.field<&CSetWantsEnabledAction::m_part>("m_sComponentName", "");
    d.field<&CSetWantsEnabledAction::m_on>("m_bEnabled", true);
}
void CSetAnimationForImpact::declare(Declare<CSetAnimationForImpact>& d) {
    d.field<&CSetAnimationForImpact::m_front>("m_sFrontImpact", "");
    d.field<&CSetAnimationForImpact::m_back>("m_sBackImpact", "");
    d.field<&CSetAnimationForImpact::m_waits_for_end>("m_bWaitAnimEnd", false);
    d.field<&CSetAnimationForImpact::m_waits_if_frozen>("m_bWaitIfFrozen", true);
}
void CSetEndAnimAction::declare(Declare<CSetEndAnimAction>& d) {
    d.field<&CSetEndAnimAction::m_forced>("m_bForce", false);
    d.field<&CSetEndAnimAction::m_waits_for_end>("m_bWaitAnimEnd", false);
    d.field<&CSetEndAnimAction::m_waits_if_frozen>("m_bWaitIfFrozen", true);
    d.field<&CSetEndAnimAction::m_goes_on_from>("m_bSyncWithCurrent", false);
}
void CSetCrazyEndAnimAction::declare(Declare<CSetCrazyEndAnimAction>&) {}
void CAttackAction::declare(Declare<CAttackAction>& d) {
    d.field<&CAttackAction::m_attack>("m_sAttack", "");
    d.field<&CAttackAction::m_attack_name>("m_sAttackBlc", "");
    d.field<&CAttackAction::m_ends_it_first>("m_bWaitOnAbort", true);
}
void CCheckCancelAttackOrderAction::declare(Declare<CCheckCancelAttackOrderAction>& d) { d.field<&CCheckCancelAttackOrderAction::m_minds_look>("m_bCheckRotation", true); }
void CGotoAction::declare(Declare<CGotoAction>&) {}
void CFollowPathAction::declare(Declare<CFollowPathAction>& d) {
    using C = CFollowPathAction;
    d.field<&C::m_change_after>("m_fTimeToChangePath", 10.0f);
    d.field<&C::m_radius>("m_fRadiusOffset", 0.0f);
    d.field<&C::m_looks_to_first>("m_bLookToInitialPathNode", true);
    d.choice<&C::m_type, kPathTypes>("m_ePathType", "Loop");
    d.field<&C::m_begins_toward_player>("m_bStartGoingToThePlayer", false);
    d.field<&C::m_ignores_collision>("m_bIgnoreCollisionInPath", false);
}
void CPatrolBlcPosAction::declare(Declare<CPatrolBlcPosAction>& d) {
    using C = CPatrolBlcPosAction;
    d.field<&C::m_looks_along>("m_bUpdateViewDirection", true);
    d.field<&C::m_left_offset>("m_vLeftOffset", {0, 0, 0});
    d.field<&C::m_left_offset_name>("m_sLeftOffset", "");
    d.field<&C::m_right_offset>("m_vRightOffset", {0, 0, 0});
    d.field<&C::m_right_offset_name>("m_sRightOffset", "");
    d.field<&C::m_left_path_offset>("m_fLeftPathOffset", -1.0f);
    d.field<&C::m_left_path_offset_name>("m_sLeftPathOffset", "");
    d.field<&C::m_right_path_offset>("m_fRightPathOffset", -1.0f);
    d.field<&C::m_right_path_offset_name>("m_sRightPathOffset", "");
}
void CStorePosInBlcAction::declare(Declare<CStorePosInBlcAction>& d) {
    d.field<&CStorePosInBlcAction::m_entity_name>("m_sEntityNameBlc", "");
    d.field<&CStorePosInBlcAction::m_value>("m_sPropName", "");
}
void CWasImpacted::declare(Declare<CWasImpacted>& d) {
    d.field<&CWasImpacted::m_within>("m_fTime", 1.0f);
    d.field<&CWasImpacted::m_from_behind>("m_bCheckTargetInTheBack", false);
}
void CTurnWhenImpacted::declare(Declare<CTurnWhenImpacted>& d) { d.field<&CTurnWhenImpacted::m_within>("m_fTimeSinceLastImpact", 1.0f); }
void CCheckDamageAndTurnAction::declare(Declare<CCheckDamageAndTurnAction>& d) {
    using C = CCheckDamageAndTurnAction;
    d.field<&C::m_damage>("m_fDamage", 0.0f);
    d.field<&C::m_damage_name>("m_sDamage", "");
    d.field<&C::m_seconds>("m_fTimeToTurn", 1.0f);
    d.field<&C::m_seconds_name>("m_sTimeToTurn", "");
}

bool CIsDead::holds() const { return is_dead(m_entity); }

bool CIsElectrified::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && 0 < ai->m_electrified_for;
}

bool CIsFrozen::holds() const { return m_entity && is_frozen(*m_entity); }

bool CIsAIIgnored::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && (ai->m_ignored || ai->shown_placeholder());
}

bool CCurrentActionCondition::holds() const { return m_entity && action_goes_on(*m_entity, m_action); }

bool CHasTrackAtCondition::holds() const { return m_entity && action_has(*m_entity, m_tag.c_str()); }

BehaviorStatus CIdleAction::run(float) {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    CAINavigationComponent* const navigation = target && ai_of(m_entity) ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return kRunning;
    NavigationOrder stand;
    stand.kind = NavigationOrder::Kind::kStand;
    stand.how_much = 0.0f;
    stand.place = m_entity->place.place();
    if (m_looks_at_target) {
        const float to = canonical(target->place.place().x - stand.place->x);
        stand.look = Vector3{to > 0 ? 1.0f : to < 0 ? -1.0f : 0.0f, 0, 0};
    } else if (const NavigationMode* const mode = navigation->mode()) {
        stand.look = mode->m_order.look;
    }
    navigation->order(stand, true);
    return kRunning;
}

void CWaitAction::begin() {
    m_waited = 0;
    m_most = m_seconds;
    if (!m_seconds_name.empty()) find_number(m_entity, m_seconds_name, &m_most);
    m_first = m_at_least_a_step;
}

void CWaitRandomAction::begin() {
    CWaitAction::begin();
    const float share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    m_most = canonical(canonical(-m_by + canonical(share * canonical(m_by + m_by))) + m_most);
}

BehaviorStatus CWaitAction::run(float delta) {
    m_waited = canonical(m_waited + delta);
    if (!(m_most > m_waited) && !m_first) return kSuccess;
    m_first = false;
    return kRunning;
}

namespace {
// Where the middle of a path of one line is, from left to right.
std::optional<float> middle_of(const LevelPath* path) {
    if (!path || path->lines.size() != 1) return std::nullopt;
    const Bounds3 its = path->bounds(0);
    return canonical(canonical(its.least.x + its.most.x) * 0.5f);
}
}  // namespace

// FIX (A): without a target, or without a navigation, the original reads through null.
void CFollowPathAction::follow() {
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (!navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kFollowPath;
    order.how_much = m_share;
    order.follow.path = m_path;
    order.follow.type = m_type;
    const CEntity* const target = m_begins_toward_player ? target_of(*m_entity) : nullptr;
    if (target) {
        const Vector3 there = target->place.place(), here = m_entity->place.place();
        order.follow.begins_toward = Vector3{canonical(there.x - here.x), canonical(there.y - here.y), canonical(there.z - here.z)};
    }
    if (m_radius > 0) order.follow.radius_offset = m_radius;
    order.follow.looks_to_path = m_looks_to_first;
    order.follow.ignores_collision = m_ignores_collision;
    navigation->order(order, true);
}

const LevelPath* CFollowPathAction::choose_path() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai ? ai->choose_path() : nullptr;
}

bool CFollowPathAction::stays_on_path() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->target_is_over(*m_path);
}

// When an action has just had it move, it goes on to a path on the side that it looks to, if its own is behind it.
void CFollowPathAction::begin() {
    const CAIComponent* const ai = ai_of(m_entity);
    if (!ai) return;
    m_time = m_share = 0;
    m_goes_on = false;
    m_path = choose_path();
    const CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (navigation && navigation->m_is_held && *navigation->m_joint.c_str()) {
        if (const std::optional<float> middle = middle_of(m_path)) {
            const float x = m_entity->place.place().x, angle = m_entity->place.angles().y;
            if ((angle > 0 && *middle < x) || (angle < 0 && *middle > x)) {
                if (const LevelPath* const other = ai->path_in_front()) m_path = other, m_goes_on = true;
            }
        }
    }
    if (m_path) follow();
}

BehaviorStatus CFollowPathAction::run(float delta) {
    if (!m_path) return kRunning;
    if (m_entity && action_has(*m_entity, "Ignore Follow Path Action Speed Interpolation")) {
        m_share = 1.0f;
    } else {
        const float share = canonical(m_share + delta);
        m_share = share <= 0 ? 0.0f : share >= 1.0f ? 1.0f : share;
    }
    const CAIComponent* const ai = ai_of(m_entity);
    if (CAINavigationComponent* const navigation = ai ? navigation_of(*m_entity) : nullptr) {
        NavigationOrder order;
        order.kind = NavigationOrder::Kind::kFollowPath;
        order.how_much = m_share;
        navigation->order(order, false);
    }
    m_time = canonical(m_time + delta);
    if (!ai) return kRunning;
    if (m_goes_on) {                                 // until the one that it would choose is in front of it, or is this one
        const LevelPath* const better = choose_path();
        if (better == m_path) {
            m_goes_on = false;
        } else {
            if (const std::optional<float> middle = middle_of(better)) {
                const float x = m_entity->place.place().x, angle = m_entity->place.angles().y;
                if ((angle > 0 && *middle > x) || (angle < 0 && *middle < x)) {
                    m_goes_on = false;
                    m_path = better;
                    m_time = 0;
                    follow();
                }
            }
            if (m_goes_on) return kRunning;
        }
    }
    if (!ai->may_change_path() || (stays_on_path() && !(m_time >= m_change_after))) return kRunning;
    const LevelPath* const better = choose_path();
    if (better && better != m_path) {
        m_path = better;
        m_time = 0;
        follow();
    }
    return kRunning;
}

void CFollowPathAction::ends(BehaviorStatus) {
    CAINavigationComponent* const navigation = ai_of(m_entity) ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return;
    NavigationOrder stand;
    stand.kind = NavigationOrder::Kind::kStand;
    stand.look = Vector3{m_entity->place.angles().y > 0 ? 1.0f : -1.0f, 0, 0};
    stand.how_much = 0.0f;
    stand.place = m_entity->place.place();
    navigation->order(stand, true);
}

void CPatrolBlcPosAction::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CPatrolBlcPosAction::begin() {
    m_stopped = false;
    m_going = Going::kUnknown;
    if (CEnemyMovement* const moves = enemy_movement_of(m_entity)) listen_to(moves);
}

void CPatrolBlcPosAction::stepped(How how) {
    if (how == How::kForward) m_stopped = false;
    if (how != How::kStopped || m_stopped) return;
    const int32_t angle = std::bit_cast<int32_t>(shown_angles(*m_entity).y);
    const bool to_left = uint32_t(angle) > 0xBFC00000, to_right = angle > 0x3FC00000;   // past -1.5 and 1.5, compared as bits
    if (m_going != Going::kLeft && m_going != Going::kRight) return;
    const bool left = m_going == Going::kLeft;
    if (left ? to_left : to_right) m_going = left ? Going::kRight : Going::kLeft;
    else if (left ? to_right : to_left) m_going = Going::kTurns;
    else return;
    m_stopped = true;
}

// How far from the end it turns back.
float CPatrolBlcPosAction::offset(const StringId& number, const Vector3& usual, const StringId& place, float most) const {
    float its = -1.0f;
    find_number(m_entity, number, &its);
    if (!(its < 0)) return its;
    Vector3 at = usual;
    if (!place.empty()) find_place(m_entity, place, &at);
    return canonical(std::fabs(canonical(std::fabs(at.x) - most)));
}

// FIX (A): without a target it goes nowhere, where the original reads through null.
BehaviorStatus CPatrolBlcPosAction::run(float) {
    const CAIComponent* const ai = ai_of(m_entity);
    CAINavigationComponent* const navigation = ai ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return kFailed;
    const CEntity* const target = target_of(*m_entity);
    if (!target || !ai->own() || ai->own()->m_follows != CCharClassAIComponent::Follows::kGround || ai->m_path.lines() == 0) return kRunning;
    const Vector3 here = m_entity->place.place(), there = target->place.place();
    const float left = ai->m_path.line(0).from.x, right = ai->m_path.line(ai->m_path.lines() - 1).to.x;
    if (m_going == Going::kUnknown || m_going == Going::kTurns) {
        if (action_has(*m_entity, "Turn")) m_going = Going::kTurns;
        else m_going = m_entity->place.angles().y < 0 ? Going::kLeft : Going::kRight;
    }
    if (m_going == Going::kTurns) return kRunning;
    const bool to_left = m_going == Going::kLeft;
    Vector3 goal = here;
    if (to_left) goal.x = canonical(left + offset(m_left_path_offset_name, m_left_offset, m_left_offset_name, ai->m_most_before));
    else goal.x = canonical(right - offset(m_right_path_offset_name, m_right_offset, m_right_offset_name, ai->m_most_after));
    if (ai->m_reached && (to_left ? there.x > left && here.x > there.x : there.x < right && here.x < there.x)) goal = there;
    NavigationOrder go;
    go.kind = NavigationOrder::Kind::kStand;
    if (m_looks_along) go.look = Vector3{to_left ? -1.0f : 1.0f, 0, 0};
    go.how_much = 1.0f;
    go.place = goal;
    navigation->order(go, true);
    if (to_left ? !(goal.x > here.x) : !(goal.x < here.x)) return kRunning;
    if (to_left ? crt::gt_or_nan(there.x, left) && crt::gt_or_nan(here.x, there.x) : crt::lt_or_nan(there.x, right) && crt::lt_or_nan(here.x, there.x)) return kRunning;
    m_going = Going::kTurns;
    if (CEnemyMovement* const moves = enemy_movement_of(m_entity)) moves->turn_round();
    return kRunning;
}

void CPatrolBlcPosAction::ends(BehaviorStatus) {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    CAINavigationComponent* const navigation = ai_of(m_entity) ? navigation_of(*m_entity) : nullptr;
    if (target && navigation) {
        NavigationOrder stand;
        stand.kind = NavigationOrder::Kind::kStand;
        stand.place = target->place.place();
        stand.look = Vector3{stand.place->x > m_entity->place.place().x ? 1.0f : -1.0f, 0, 0};
        stand.how_much = 0.0f;
        navigation->order(stand, true);
    }
    if (enemy_movement_of(m_entity)) listen_to(nullptr);
}

BehaviorStatus CStorePosInBlcAction::run(float) {
    const CEntity* whose = nullptr;
    String name;
    if (!m_entity_name.empty() && find_text(m_entity, m_entity_name, &name)) whose = game_entities().find(StringId(name.c_str()), EntityLists::kAsScripts);
    if (!whose) whose = m_entity;
    if (!whose) return kFailed;
    if (CAIComponent* const ai = ai_of(m_entity)) ai->m_values.set(CAIComponent::section(), m_value, whose->place.place());
    return kSuccess;
}

bool CCanAttackCondition::holds() const {
    CAIComponent* const ai = ai_of(m_entity);
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    CAttack* attack = find_attack(ai, m_attack);
    if (!target || !ai || !(attack || m_takes_other)) return false;
    AttackAsked asked{.m_own = m_entity, .m_minds_look = m_minds_turn, .m_done = &ai->m_done};
    if (!m_any_distance) asked.m_far = asked.m_near = ai->distance_for_attacks(*target);
    if (!attack) attack = ai->choose_attack(asked, false);
    else if (!attack->may_be_chosen(asked, ai->m_preset)) return false;
    if (!attack) return false;
    const CAIAttackComponent* const part = attacks_of(m_entity);
    return part && part->may_begin(*attack, 0) && !action_has(*m_entity, "Turn");
}

void CAttackAction::begin() {
    m_begun = false;
    String name = m_attack;
    if (!m_attack_name.empty()) find_text(m_entity, m_attack_name, &name);
    CAttack* const attack = find_attack(ai_of(m_entity), name);
    CAIAttackComponent* const part = attacks_of(m_entity);
    if (part && attack) m_begun = part->begin(-1.0f, attack, 0, StringId(""), 0);
}

bool CAttackAction::attacks() const {
    const CAIAttackComponent* const part = attacks_of(m_entity);
    return part && part->m_attacks;
}

BehaviorStatus CAttackAction::run(float) {
    if (m_begun) return attacks() ? kRunning : kSuccess;
    if (m_entity) AttackTurns::give_up(*m_entity);
    return kFailed;
}

BehaviorStatus CAttackAction::abort() { return m_begun && m_ends_it_first && attacks() ? kAborting : kAborted; }

BehaviorStatus CCheckCancelAttackOrderAction::run(float) {
    const CAIComponent* const ai = ai_of(m_entity);
    const CAIAttackComponent* const part = attacks_of(m_entity);
    if (!ai || !ai->m_chosen || (part && part->m_attack)) return kRunning;
    if (!dynamic_cast<const CAttackPreset_Default*>(ai->m_chosen->preset(ai->m_preset))) return kRunning;
    AttackAsked asked{.m_own = m_entity, .m_done = &ai->m_done};
    asked.m_minds_look = m_minds_look, asked.m_disabled_too = true;
    if (!ai->m_chosen->may_be_chosen(asked, ai->m_preset)) AttackTurns::give_up(*m_entity);
    return kRunning;
}

const char* CSetCrazyEndAnimAction::end_action() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->own() ? ai->own()->m_crazy_end_action.c_str() : "";
}

void CSetElectrifiedEndAnimAction::set_defaults() {
    CSetEndAnimAction::set_defaults();
    m_forced = true;
}

const char* CSetElectrifiedEndAnimAction::end_action() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->own() ? ai->own()->m_electrified_end_action.c_str() : "";
}

namespace {
// For a node that started that action: whether it goes on waiting. Inline at 0x0027BD3C and 0x00280D88.
bool waits_for(const CEntity* entity, const StringId& action, bool if_frozen) {
    const CAnimationComponent* const its = entity ? animation_of(*entity) : nullptr;
    return (its && its->asked_for() == action && !its->is_over()) || (if_frozen && entity && is_frozen(*entity));
}
}  // namespace

std::string CSetAnimAction::asked() const {
    String text(m_action.c_str());
    if (!m_action_name.empty()) find_text(m_entity, m_action_name, &text);
    return text.length() ? text.c_str() : "";
}

// FIX (A): without a tree the original reads through null as it asks which frame the last one is at.
void CSetAnimAction::begin() {
    m_started = false;
    std::string action = asked();
    const CAnimationComponent* const its = m_entity ? animation_of(*m_entity) : nullptr;
    if (action.empty() || !its) return;
    if (m_least_suffix >= 0 && m_most_suffix >= 0) {
        const int32_t end = m_most_suffix + 1;
        m_suffix = m_least_suffix;
        if (end != m_least_suffix) m_suffix += (crt::random() & 0x7FFF) % (end - m_least_suffix);
        action += std::to_string(m_suffix);
    }
    m_started = start_action(*m_entity, action.c_str(), (m_forced ? kOnlyAfter : 0u) | (m_updates_model ? kUpdatesModel : 0u), m_goes_on_from ? its->frame_in("FullBody") : 0);
    if (m_started) return;
    const char* const before = its->m_place == 1 ? "left" : its->m_place == 2 ? "right" : its->m_place == 4 ? "water" : "";
    m_started = plays_action(*m_entity, (before + action).c_str());
}

BehaviorStatus CSetAnimAction::run(float) {
    if (!m_started) return kFailed;
    if (!m_waits_for_end) return kSuccess;
    std::string action = asked();
    if (m_suffix >= 0) action += std::to_string(m_suffix);
    return waits_for(m_entity, StringId(action.c_str()), m_waits_if_frozen) ? kRunning : kSuccess;
}

void CSetWantsEnabledAction::begin() {
    CComponent* const its = m_entity ? m_entity->part(m_part) : nullptr;
    if (its) its->enable(m_on);
    m_how = its ? kSuccess : kFailed;
}

void CSetAnimationForImpact::begin() {
    m_started = false;
    const auto* const life = dynamic_cast<const CLifeComponent*>(m_entity->way(Way::kEnemyLife));
    const auto* const moves = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    const CAIComponent* const ai = ai_of(m_entity);
    if (!life || !moves || !ai) return;
    const Vector3 looks = ai->looks_along(*moves), &way = life->m_hit_toward;
    m_action = looks.x * -way.x + looks.y * -way.y + looks.z * -way.z < 0 ? m_back : m_front;
    m_started = start_action(*m_entity, m_action.c_str());
}

BehaviorStatus CSetAnimationForImpact::run(float) {
    if (!m_started) return kFailed;
    return m_waits_for_end && waits_for(m_entity, m_action, m_waits_if_frozen) ? kRunning : kSuccess;
}

BehaviorStatus CSetEndAnimAction::run(float) {
    if (!m_started) {
        StringId action(end_action());
        if (allowed_by()[0]) {
            const ActionCall::Span* const allowed = m_entity ? action_tag(*m_entity, allowed_by()) : nullptr;
            if (!allowed) return kRunning;
            if (action.empty()) return kFailed;
            StringId other;
            if (allowed->arguments && names_action(*allowed->arguments, &other) && !other.empty()) action = other;
        }
        if (action.empty()) return kFailed;
        const CAnimationComponent* const its = animation_of(*m_entity);
        m_started = start_action(*m_entity, action.c_str(), m_forced ? kOnlyAfter : 0, m_goes_on_from && its ? its->frame_in("FullBody") : 0) || plays_action(*m_entity, action.c_str());
        if (!m_started) return kFailed;
    }
    if (!m_waits_for_end) return kSuccess;
    const StringId action(end_action());             // not another that a tag named
    if (action.empty()) return kFailed;
    return waits_for(m_entity, action, m_waits_if_frozen) ? kRunning : kSuccess;
}

// FIX (A), as in the next one: without a target none is behind it, where the original reads through null.
bool CWasImpacted::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    if (!ai || ai->m_since_impact == -1.0f || !(m_within > ai->m_since_impact)) return false;
    if (!m_from_behind) return true;
    const CEnemyMovement* const moves = enemy_movement_of(m_entity);
    const CEntity* const target = target_of(*m_entity);
    return moves && !moves->keeps_its_angles() && target && is_behind(*m_entity, *target);
}

BehaviorStatus CTurnWhenImpacted::run(float) {
    CAIComponent* const ai = ai_of(m_entity);
    if (!ai) return kSuccess;
    if (!action_has(*m_entity, "Turn")) {
        CEnemyMovement* const moves = enemy_movement_of(m_entity);
        if (!moves || moves->keeps_its_angles() || ai->m_since_impact == -1.0f || !(m_within > ai->m_since_impact)) return kFailed;
        const CEntity* const target = target_of(*m_entity);
        if (!target || !is_behind(*m_entity, *target) || !turn_round(*m_entity, *moves)) return kRunning;
    }
    ai->m_since_impact = -1.0f;
    return kSuccess;
}

BehaviorStatus CCheckDamageAndTurnAction::run(float) {
    static const StringId kDamaged("bDamaged"), kSoFar("fAccumulatedDamage");
    CAIComponent* const ai = ai_of(m_entity);
    if (!ai || action_has(*m_entity, "Turn")) return kRunning;
    bool was_hurt = false;
    find_flag(m_entity, kDamaged, &was_hurt);
    float enough = m_damage, so_far = 0;
    if (was_hurt) {
        if (!m_damage_name.empty()) find_number(m_entity, m_damage_name, &enough);
        find_number(m_entity, kSoFar, &so_far);
    }
    if (!was_hurt || !(so_far >= enough)) {
        float seconds = m_seconds;
        if (!m_seconds_name.empty()) find_number(m_entity, m_seconds_name, &seconds);
        if (!((ai->m_reached ? ai->m_reached_for : 0.0f) >= seconds)) return kRunning;
    }
    CEnemyMovement* const moves = enemy_movement_of(m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (!moves || moves->keeps_its_angles() || !target) return kRunning;
    if (ai->own() && ai->own()->m_follows == CCharClassAIComponent::Follows::kGround && ai->m_path.lines() > 0) {   // over its path, not past the ends
        const float there = target->place.place().x;
        if (!(there > ai->m_path.line(0).from.x) || !(there < ai->m_path.line(ai->m_path.lines() - 1).to.x)) return kRunning;
    }
    if (!is_behind(*m_entity, *target) || !turn_round(*m_entity, *moves)) return kRunning;
    ai->m_values.set(CAIComponent::section(), kSoFar, 0.0f);
    return kSuccess;
}

}  // namespace msr::game
