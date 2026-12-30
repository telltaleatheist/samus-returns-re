#include "game/behavior/ridley_behaviors.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/ridley_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CRidleyChaseTargetAction::s_class = a_class<CRidleyChaseTargetAction, CChaseTargetAction>("CRidleyChaseTargetAction");
constinit CClass CRidleyFlyingChaseTargetAction::s_class = a_class<CRidleyFlyingChaseTargetAction, CChaseTargetAction>("CRidleyFlyingChaseTargetAction");

namespace {

constexpr float kLittle = 0.001f;
bool is_about(float x, float what) { return !(canonical(x - kLittle) > what) && !(canonical(x + kLittle) < what); }

float length(float x, float y, float z) { return canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))); }

float speed_for(float far, bool low) {
    const float most = low ? 1.5f : 4.0f;
    if (far > 500.0f) return std::min(canonical(far * 0.002f), most);
    return far < 200.0f ? std::max(canonical(far * 0.005f), 0.2f) : 1.0f;
}

}  // namespace

BehaviorStatus CRidleyFlyingChaseTargetAction::run(float delta) {
    const BehaviorStatus how = CChaseTargetAction::run(delta);
    auto* const ai = m_entity ? dynamic_cast<CRidleyAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    CAINavigationComponent* const navigation = m_entity ? navigation_of(*m_entity) : nullptr;
    auto* const moves = m_entity ? dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kMovement)) : nullptr;
    if (how == BehaviorStatus::kRunning && ai && ai->own() && target && navigation && moves && m_entity->way(Way::kAnimation)) goes_on(*ai, target->place.place(), *navigation, *moves);
    return how;
}

void CRidleyFlyingChaseTargetAction::goes_on(CRidleyAIComponent& ai, const Vector3& there, CAINavigationComponent& navigation, CEnemyMovement& moves) {
    const CCharClassRidleyAIComponent& its = ai.settings();
    const Vector3 here = m_entity->place.place();
    const float floor = ai.m_room.least.y, turned = m_entity->place.angles().y;
    const bool turns = action_has(*m_entity, "Turn");
    const bool low = canonical(there.y - floor) <= its.m_high_from || action_has(*m_entity, "Ridley Lock To Ground");
    Vector3 goal = m_goal, look = m_look;
    goal.y = low ? canonical(its.m_flies_at + floor) : there.y;

    float how_much = m_how_much;
    const bool looks_at_her = (turned > 0 && here.x < there.x) || (turned < 0 && there.x < here.x);
    if (!is_about(how_much, 1.0f) && std::fabs(canonical(here.y - goal.y)) >= 25.0f && (!turns || looks_at_her)) how_much = 1.0f;

    if (moves.collider() != ai.m_flying) {
        m_entity->place.take_angles({0, turned, 0});
        m_entity->was_turned = true;
    } else if (m_does == Does::kGoes && moves.shows != 6 && !turns && !action_has(*m_entity, "Attack")) {
        look.y = canonical(std::clamp(canonical(goal.x - here.x), -400.0f, 400.0f) * 0.0025f);
        if (turned > 0) look.y = -look.y;
        look.y = canonical(look.y * 0.5f);
        const float one = canonical(1.0f / canonical(length(look.x, look.y, look.z) + 0.0001f));
        look = {canonical(look.x * one), canonical(look.y * one), canonical(look.z * one)};
    }
    const bool looks_away = (turned > 0 && here.x > there.x) || (turned < 0 && there.x > here.x);
    if (looks_away && !is_about(how_much, 0) && !action_has(*m_entity, "Ridley Allow Flying Chase Back")) how_much = 0;

    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = look;
    order.how_much = how_much;
    order.place = goal;
    navigation.order(order, false);
    m_how_much = how_much;
    m_goal = goal;
    ai.m_speed_factor = speed_for(length(canonical(goal.x - here.x), canonical(goal.y - here.y), canonical(goal.z - here.z)), low);
}

void CRidleyFlyingChaseTargetAction::ends(BehaviorStatus how) {
    CChaseTargetAction::ends(how);
    if (CAIComponent* const ai = ai_of(m_entity)) ai->m_speed_factor = 1.0f;
}

}  // namespace msr::game
