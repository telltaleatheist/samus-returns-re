#include "game/behavior/omega_behaviors.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/engine/game_object.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity.h"
#include "game/world/omega_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass COmegaCanDodgePowerBombCondition::s_class = a_class<COmegaCanDodgePowerBombCondition, CBaseCondition>("COmegaCanDodgePowerBombCondition");
constinit CClass COmegaDodgePowerBombAction::s_class = a_class<COmegaDodgePowerBombAction, CBaseAction>("COmegaDodgePowerBombAction");

namespace {

// The leap that its path has room for behind it, or null.
const char* leap_of(CEntity& own, const COmegaAIComponent& ai) {
    constexpr float kShort = 1125, kLong = 1500;
    if (ai.m_path.lines() == 0) return nullptr;
    const float at = own.place.place().x;
    const float room = own.place.angles().y > 0 ? canonical(at - ai.m_path.line(0).from.x) : canonical(ai.m_path.line(ai.m_path.lines() - 1).to.x - at);
    return plane::whole(room) >= plane::whole(kLong) ? "attackdodgepowerbomb3" : plane::whole(room) >= plane::whole(kShort) ? "attackdodgepowerbomb2" : nullptr;
}

bool is_in_danger(const CEntity& own) {
    constexpr float kLaid = 0.5f;                    // seconds
    const CEntity* const bomb = g_game->m_power_bomb.get();
    const auto* const its = bomb ? dynamic_cast<const CPowerBombMovement*>(bomb->way(Way::kMovement)) : nullptr;
    if (!its || plane::whole(its->m_waited) < plane::whole(kLaid)) return false;
    const Vector3 at = own.place.place(), there = bomb->place.place();
    const float x = canonical(at.x - there.x), y = canonical(at.y - there.y), z = canonical(at.z - there.z);
    return canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))) < its->m_farthest_reach;
}

const COmegaAIComponent* omega_of(const CEntity& own) { return dynamic_cast<const COmegaAIComponent*>(own.way(Way::kAI)); }

}  // namespace

bool COmegaCanDodgePowerBombCondition::holds() const {
    if (!is_in_danger(*m_entity)) return false;
    const COmegaAIComponent* const ai = omega_of(*m_entity);
    if (!ai) return true;
    const char* const leap = ai->m_has_shell ? leap_of(*m_entity, *ai) : nullptr;
    const CAnimationComponent* const animation = animation_of(*m_entity);
    return leap && animation && animation->may_play(StringId(leap), 0);
}

BehaviorStatus COmegaDodgePowerBombAction::run(float) {
    const COmegaAIComponent* const ai = m_entity ? omega_of(*m_entity) : nullptr;
    const char* const leap = ai ? leap_of(*m_entity, *ai) : nullptr;
    return leap && start_action(*m_entity, leap) ? BehaviorStatus::kSuccess : BehaviorStatus::kFailed;
}

}  // namespace msr::game
