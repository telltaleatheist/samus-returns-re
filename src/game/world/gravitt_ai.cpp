#include "game/world/gravitt_ai.h"

#include <memory>

#include "game/collision/plane.h"
#include "game/combat/hit.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"

namespace msr::game {

constinit CClass CCharClassGravittClawAttack::s_class = a_class<CCharClassGravittClawAttack, CCharClassAttack>("CCharClassGravittClawAttack");
constinit CClass CGravittClawAttack::s_class = a_class<CGravittClawAttack, CAttack>("CGravittClawAttack");
constinit CClass CCharClassGravittAIComponent::s_class = a_class<CCharClassGravittAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassGravittAIComponent");
constinit CClass CGravittAIComponent::s_class = a_class<CGravittAIComponent, CBehaviorTreeAIComponent>("CGravittAIComponent");
constinit CClass CCharClassGravittAdamantAIComponent::s_class = a_class<CCharClassGravittAdamantAIComponent, CCharClassGravittAIComponent>("CCharClassGravittAdamantAIComponent");
constinit CClass CGravittAdamantAIComponent::s_class = a_class<CGravittAdamantAIComponent, CGravittAIComponent>("CGravittAdamantAIComponent");

bool CGravittClawAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!m_entity->way(Way::kAnimation) || action_has(*m_entity, "Turn") || !CAttack::may_be_chosen(asked, number)) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    return ai && ai->m_reached;                      // FIX (A): without an AI the original reads through null
}

void CCharClassGravittAIComponent::declare(Declare<CCharClassGravittAIComponent>& d) {
    d.field<&CCharClassGravittAIComponent::m_attack_distance>("m_fAttackDistance", 280.0f);
}

void CCharClassGravittAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = false;
    m_same_from_both_sides = true;
}

void CCharClassGravittAIComponent::add_attacks() {
    m_claws.m_name = StringId("CLAW");
    m_claws.m_action = StringId("attack");
    m_claws.m_flying = CCharClassAttack::Flying::kNot;
    m_claws.m_after_begin = 0.33f;
    m_claws.m_sight = Sight::kPosition;
    m_claws.m_most_distance = m_attack_distance;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = preset->m_most_pause = 0.2f;
    preset->m_looks_to_target = true;
    preset->m_player_is = CAttackPreset_Default::kOnFloor;
    m_claws.add_preset(std::move(preset));
}

void CGravittAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_claws);
    const auto* const own = dynamic_cast<const CCharClassGravittAIComponent*>(its);
    m_claws.take_settings(own ? &own->m_claws : nullptr);
}

// Buried it is hurt by anything. Else it ducks into its shell, which keeps off all but the strong shots, and the wave beam unless that comes from below.
HitResult CGravittAIComponent::met_hit(Hit& hit) {
    constexpr uint32_t kGoesIn = kMissile | kSuperMissile | kBomb | kPowerBomb | kWeaponBoost | kEnergyShield | kSpiderImpulse | kPlasmaBeam;
    constexpr uint32_t kFromBelow = 0xBED1EB85;      // -0.41, compared as bits; from 0x0036844C
    if (const HitResult answer = CBehaviorTreeAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if (is_frozen(*entity) || !entity->way(Way::kAnimation)) return HitResult::kNothing;
    if (action_has(*entity, "Buried")) return HitResult::kHurt;
    if (!action_has(*entity, "Block") && !start_action(*entity, "block")) return HitResult::kNothing;
    if (hit.m_kinds & kGoesIn) return HitResult::kNothing;
    const bool from_below = uint32_t(plane::whole(hit.m_contact.m_normal.y)) >= kFromBelow && !(hit.m_contact.m_toward.y < 0);
    return hit.m_kinds & kWaveBeam && from_below ? HitResult::kNothing : HitResult::kNoHarm;
}

// Unlike others it doesn't note that it was hit.
HitResult CGravittAdamantAIComponent::met_hit(Hit& hit) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;        // 0x00255CBC
    hit.m_without_turn = true;
    return hit.m_kinds & kIceBeam ? HitResult::kNoHarm : HitResult::kNothing;
}

}  // namespace msr::game
