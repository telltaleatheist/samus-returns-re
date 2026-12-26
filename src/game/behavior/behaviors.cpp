#include "game/behavior/behaviors.h"

#include <cmath>
#include <optional>

#include "crt/arm_float.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/entity.h"
#include "game/world/scenario.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;

constinit CClass CIsDead::s_class = a_class<CIsDead, CBaseCondition>("CIsDead");
constinit CClass CIsElectrified::s_class = a_class<CIsElectrified, CBaseCondition>("CIsElectrified");
constinit CClass CIsAIIgnored::s_class = a_class<CIsAIIgnored, CBaseCondition>("CIsAIIgnored");
constinit CClass CHasTrackAtCondition::s_class = a_class<CHasTrackAtCondition, CBaseCondition>("CHasTrackAtCondition");
constinit CClass CCanAttackCondition::s_class = a_class<CCanAttackCondition, CBaseCondition>("CCanAttackCondition");
constinit CClass CBaseAction::s_class = an_abstract_class<CBaseAction, CBehavior>("CBaseAction");
constinit CClass CIdleAction::s_class = a_class<CIdleAction, CBaseAction>("CIdleAction");
constinit CClass CWaitAction::s_class = a_class<CWaitAction, CBaseAction>("CWaitAction");
constinit CClass CSetEndAnimAction::s_class = an_abstract_class<CSetEndAnimAction, CBaseAction>("CSetEndAnimAction");
constinit CClass CSetCrazyEndAnimAction::s_class = a_class<CSetCrazyEndAnimAction, CSetEndAnimAction>("CSetCrazyEndAnimAction");
constinit CClass CAttackAction::s_class = a_class<CAttackAction, CBaseAction>("CAttackAction");
constinit CClass CGotoAction::s_class = an_abstract_class<CGotoAction, CBaseAction>("CGotoAction");
constinit CClass CFollowPathAction::s_class = a_class<CFollowPathAction, CGotoAction>("CFollowPathAction");

namespace {
constexpr Choices<CFollowPathAction::PathType>::Choice kPathTypeNames[] = {
    {"Once", CFollowPathAction::PathType::kOnce}, {"PingPong", CFollowPathAction::PathType::kPingPong}, {"Loop", CFollowPathAction::PathType::kLoop},
};
constexpr Choices<CFollowPathAction::PathType> kPathTypes{kPathTypeNames, CFollowPathAction::PathType::kNone, true};

CAIComponent* ai_of(const CEntity* entity) { return entity ? dynamic_cast<CAIComponent*>(entity->way(Way::kAI)) : nullptr; }

// The number of that name: a value of its AI, or else a setting. `number` stays without either. @ 0x005A6194, with 0x005A4CDC
void find_number(const CEntity* entity, const StringId& name, float* number) {
    CAIComponent* const ai = ai_of(entity);
    if (!ai || ai->m_values.get(CAIComponent::section(), name, number) || !ai->settings) return;
    const Field* const field = ai->settings->get_class()->field(name);
    if (!field) return;
    const Value value = field->get(*ai->settings);
    if (const float* const its = std::get_if<float>(&value)) *number = *its;
}

// The same for a text. @ 0x005A5F88, with 0x005A4BCC
void find_text(const CEntity* entity, const StringId& name, String* text) {
    CAIComponent* const ai = ai_of(entity);
    if (!ai || ai->m_values.get(CAIComponent::section(), name, text) || !ai->settings) return;
    const Field* const field = ai->settings->get_class()->field(name);
    if (!field) return;
    const Value value = field->get(*ai->settings);
    if (const char* const* const its = std::get_if<const char*>(&value)) *text = String(*its);
}

CAIAttackComponent* attacks_of(const CEntity* entity) { return entity ? dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack)) : nullptr; }

// Its AI's attack of that name; without a name the one that the AI chose.
CAttack* find_attack(CAIComponent* ai, const String& name) { return !ai ? nullptr : name.length() ? ai->attack_named(name) : ai->m_chosen; }

// How far off its target is for its attacks.
float distance_for_attacks(const CEntity& own, const CAIComponent& ai, const CEntity& target) {
    const Vector3 here = own.place.place(), there = target.place.place();
    const float x = canonical(here.x - there.x), y = canonical(here.y - there.y);
    if (ai.own() && ai.own()->m_follows == CCharClassAIComponent::Follows::kGround) return std::fabs(x);
    return canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y))));
}
}  // namespace

void CIsDead::declare(Declare<CIsDead>&) {}
void CIsElectrified::declare(Declare<CIsElectrified>&) {}
void CIsAIIgnored::declare(Declare<CIsAIIgnored>&) {}
void CHasTrackAtCondition::declare(Declare<CHasTrackAtCondition>& d) { d.field<&CHasTrackAtCondition::m_tag>("m_sTrack", ""); }
void CCanAttackCondition::declare(Declare<CCanAttackCondition>& d) {
    d.field<&CCanAttackCondition::m_attack>("m_sAttack", "");
    d.field<&CCanAttackCondition::m_minds_turn>("m_bCheckRotation", true);
    d.field<&CCanAttackCondition::m_any_distance>("m_bIgnoreDistance", false);
    d.field<&CCanAttackCondition::m_takes_other>("m_bUseSuitableAttack", false);
}
void CBaseAction::declare(Declare<CBaseAction>&) {}
void CIdleAction::declare(Declare<CIdleAction>& d) { d.field<&CIdleAction::m_looks_at_target>("m_bUpdateViewDirection", true); }
void CWaitAction::declare(Declare<CWaitAction>& d) {
    d.field<&CWaitAction::m_seconds>("m_fTime", 1.0f);
    d.field<&CWaitAction::m_seconds_name>("m_sTime", "");
    d.field<&CWaitAction::m_at_least_a_step>("m_bWaitTick", false);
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

bool CIsDead::holds() const { return is_dead(m_entity); }

bool CIsElectrified::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && 0 < ai->m_electrified_for;
}

// Left out: that a boss is while it is a placeholder (0x005A079C).
bool CIsAIIgnored::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->m_ignored;
}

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

// When an action has just had it move, it goes on to a path on the side that it looks to, if its own is behind it.
void CFollowPathAction::begin() {
    const CAIComponent* const ai = ai_of(m_entity);
    if (!ai) return;
    m_time = m_share = 0;
    m_goes_on = false;
    m_path = ai->choose_path();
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
        const LevelPath* const better = ai->choose_path();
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
    // Its AI may change paths always, by its vtable's +0x108. @ 0x005A057C
    if (ai->target_is_over(*m_path) && !(m_time >= m_change_after)) return kRunning;
    const LevelPath* const better = ai->choose_path();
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

bool CCanAttackCondition::holds() const {
    CAIComponent* const ai = ai_of(m_entity);
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    CAttack* attack = find_attack(ai, m_attack);
    if (!target || !ai || !(attack || m_takes_other)) return false;
    AttackAsked asked{.m_own = m_entity, .m_minds_look = m_minds_turn, .m_done = &ai->m_done};
    if (!m_any_distance) asked.m_far = asked.m_near = distance_for_attacks(*m_entity, *ai, *target);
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

BehaviorStatus CAttackAction::run(float) { return !m_begun ? kFailed : attacks() ? kRunning : kSuccess; }

BehaviorStatus CAttackAction::abort() { return m_begun && m_ends_it_first && attacks() ? kAborting : kAborted; }

const char* CSetCrazyEndAnimAction::end_action() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->own() ? ai->own()->m_crazy_end_action.c_str() : "";
}

BehaviorStatus CSetEndAnimAction::run(float) {
    if (m_started) return kSuccess;
    StringId action(end_action());
    if (allowed_by()[0]) {
        const ActionCall::Span* const allowed = m_entity ? action_tag(*m_entity, allowed_by()) : nullptr;
        if (!allowed) return kRunning;
        if (action.empty()) return kFailed;
        StringId other;
        if (allowed->arguments && names_action(*allowed->arguments, &other) && !other.empty()) action = other;
    }
    if (action.empty()) return kFailed;
    m_started = start_action(*m_entity, action.c_str(), m_forced ? kOnlyAfter : 0) || plays_action(*m_entity, action.c_str());
    return m_started ? kSuccess : kFailed;
}

}  // namespace msr::game
