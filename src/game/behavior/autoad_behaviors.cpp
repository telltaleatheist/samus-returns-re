#include "game/behavior/autoad_behaviors.h"

#include <bit>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/behavior/node_values.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/autoad_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/player_movement.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;

constinit CClass CAutoadSetTargetDetected::s_class = a_class<CAutoadSetTargetDetected, CBaseAction>("CAutoadSetTargetDetected");
constinit CClass CAutoadStalkTarget::s_class = a_class<CAutoadStalkTarget, CGotoAction>("CAutoadStalkTarget");
constinit CClass CTimeNotInFrustumMoreThan::s_class = a_class<CTimeNotInFrustumMoreThan, CBaseCondition>("CTimeNotInFrustumMoreThan");
constinit CClass CTimeNotInLOSMoreThan::s_class = a_class<CTimeNotInLOSMoreThan, CBaseCondition>("CTimeNotInLOSMoreThan");

namespace {

CAutoadAIComponent* autoad_of(const CEntity* entity) { return dynamic_cast<CAutoadAIComponent*>(ai_of(entity)); }

float distance_squared(const CEntity& to, const CEntity& from) {
    const Vector3 there = to.place.place(), here = from.place.place();
    const float x = canonical(there.x - here.x), y = canonical(there.y - here.y), z = canonical(there.z - here.z);
    return canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z));
}

NavigationOrder stand_at(const Vector3& place, float how_much) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = how_much;
    order.place = place;
    return order;
}

}  // namespace

void CAutoadSetTargetDetected::declare(Declare<CAutoadSetTargetDetected>& d) { d.field<&CAutoadSetTargetDetected::m_value>("m_bValue", true); }
void CAutoadStalkTarget::declare(Declare<CAutoadStalkTarget>& d) {
    using C = CAutoadStalkTarget;
    d.field<&C::m_stalks_within>("m_fStalkDistance", 250.0f);
    d.field<&C::m_waits_within>("m_fWaitDistance", 400.0f);   // which is not what it has without one
    d.field<&C::m_side>("m_fDirX", 1.0f);
    d.field<&C::m_side_name>("m_sDirX", "");
}
void CTimeNotInFrustumMoreThan::declare(Declare<CTimeNotInFrustumMoreThan>& d) { d.field<&CTimeNotInFrustumMoreThan::m_seconds>("m_fTime", 5.0f); }
void CTimeNotInLOSMoreThan::declare(Declare<CTimeNotInLOSMoreThan>& d) { d.field<&CTimeNotInLOSMoreThan::m_seconds>("m_fTime", 5.0f); }

BehaviorStatus CAutoadSetTargetDetected::run(float) {
    CAutoadAIComponent* const ai = autoad_of(m_entity);
    if (!ai) return kFailed;
    ai->set_detected(m_value);
    return kSuccess;
}

void CAutoadStalkTarget::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CAutoadStalkTarget::begin() {
    m_stopped = false;
    if (CEnemyMovement* const moves = enemy_movement_of(m_entity)) listen_to(moves);
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (target) m_is_going = canonical(m_stalks_within * m_stalks_within) < distance_squared(*target, *m_entity);   // FIX (A): without one the original reads through null
    m_goes = m_side;
    if (!m_side_name.empty()) find_number(m_entity, m_side_name, &m_goes);
}

BehaviorStatus CAutoadStalkTarget::run(float) {
    constexpr float kFarOff = 500.0f, kUnreached = 0x1.fffffep127f;
    constexpr uint32_t kBehind = 0xC2480000;         // -50, compared as bits: what is farther behind
    CAutoadAIComponent* const ai = autoad_of(m_entity);
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    const auto* const moves = m_entity ? dynamic_cast<const CSideEnemyMovement*>(m_entity->way(Way::kMovement)) : nullptr;
    if (!target || !ai || !moves) return kFailed;
    if (action_has(*m_entity, "Turn") || plays_action(*m_entity, "angry")) return kRunning;
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    const Vector3 here = m_entity->place.place();
    const auto onward = [&] { return Vector3{canonical(here.x + canonical(m_goes * kFarOff)), here.y, here.z}; };
    const float away = ai->path_distance_to(plane::xy(ai->m_last_reached), false, false);
    if (std::bit_cast<uint32_t>(away) > kBehind) {
        m_stopped = false;
        if (!navigation) return kRunning;
        m_goes = -m_goes;
        if (!m_side_name.empty()) ai->m_values.set(CAIComponent::section(), m_side_name, m_goes);   // @ 0x0029D1CC
        NavigationOrder order = stand_at(onward(), 1.0f);
        if (m_looks_along) order.look = Vector3{m_goes, 0, 0};
        navigation->order(order, true);
        return kRunning;
    }
    // FIX (A): without a player the original reads through null.
    const auto is_off_ground = [] {
        const CEntity* const her = game_entities().m_player.get();
        const auto* const its = her ? dynamic_cast<const CPlayerMovement*>(her->way(Way::kPlayerMovement)) : nullptr;
        return its && its->is_jumping();
    };
    NavigationOrder order = stand_at(here, 0.0f);
    order.look = moves->line_it_looks_along();
    if (m_stopped || (away == kUnreached && !is_off_ground())) {
        ai->set_detected(false);
    } else {
        const float within = m_is_going ? m_stalks_within : m_waits_within;
        m_is_going = !ai->sees(Sight::kPosition) || !crt::le_or_nan(distance_squared(*target, *m_entity), canonical(within * within));
        if (m_is_going) order.place = onward(), order.how_much = 1.0f;
    }
    if (navigation) navigation->order(order, true);   // FIX (A): the original goes on with null
    return kRunning;
}

void CAutoadStalkTarget::ends(BehaviorStatus) {
    if (CAINavigationComponent* const navigation = ai_of(m_entity) && target_of(*m_entity) ? navigation_of(*m_entity) : nullptr) navigation->order(stand_at(m_entity->place.place(), 0.0f), true);
    listen_to(nullptr);
}

bool CTimeNotInFrustumMoreThan::holds() const {
    const CAutoadAIComponent* const ai = autoad_of(m_entity);
    return ai && m_seconds < ai->m_off_screen_for;
}

bool CTimeNotInLOSMoreThan::holds() const {
    const CAutoadAIComponent* const ai = autoad_of(m_entity);
    return ai && m_seconds < ai->m_unseen_for;
}

}  // namespace msr::game
