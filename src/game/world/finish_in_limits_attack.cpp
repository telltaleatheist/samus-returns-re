#include "game/world/finish_in_limits_attack.h"

#include <optional>

#include "crt/arm_float.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassFinishInLimitsAttack::s_class = a_class<CCharClassFinishInLimitsAttack, CCharClassAttack>("CCharClassFinishInLimitsAttack");
constinit CClass CFinishInLimitsAttack::s_class = a_class<CFinishInLimitsAttack, CAttack>("CFinishInLimitsAttack");

void CFinishInLimitsAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_limits = dynamic_cast<const CCharClassFinishInLimitsAttack*>(its);
}

void CFinishInLimitsAttack::step(float) {
    constexpr float kAhead = 500.0f;
    CAINavigationComponent* const navigation = m_entity && m_entity->way(Way::kAI) ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return;
    const Vector3 here = m_entity->place.place(), way = ahead(m_entity->place.angles());
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = 1.0f;
    order.place = Vector3{canonical(here.x + canonical(way.x * kAhead)), canonical(here.y + canonical(way.y * kAhead)), canonical(here.z + canonical(way.z * kAhead))};
    navigation->order(order, false);
}

bool CFinishInLimitsAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return CAttack::may_be_chosen(asked, number) && ends_on_path(); }

// FIX (A): without settings of its own kind it doesn't; the original reads through null.
bool CFinishInLimitsAttack::ends_on_path() const {
    const auto* const moves = m_entity ? dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kMovement)) : nullptr;
    const auto* const ai = m_entity ? dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    if (!moves || !ai || !moves->kept_touch.m_collider || !m_its_limits) return false;
    const bool to_left = m_entity->place.angles().y < 0;
    const std::optional<float> end = ai->path_end(to_left);
    if (!end) return true;
    const float here = m_entity->place.place().x, far = carries(), past = m_its_limits->m_past_end;
    return to_left ? canonical(canonical(here - far) + past) > *end : canonical(canonical(far + here) - past) < *end;
}

}  // namespace msr::game
