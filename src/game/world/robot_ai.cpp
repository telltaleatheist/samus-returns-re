#include "game/world/robot_ai.h"

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRobotAIComponent::s_class = an_abstract_class<CCharClassRobotAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassRobotAIComponent");
constinit CClass CRobotAIComponent::s_class = a_class<CRobotAIComponent, CBehaviorTreeAIComponent>("CRobotAIComponent");

void CCharClassRobotAIComponent::declare(Declare<CCharClassRobotAIComponent>& d) { d.field<&CCharClassRobotAIComponent::m_bump_effect>("m_sBumpedFX", ""); }

HitResult CRobotAIComponent::met_hit(Hit& hit) {
    constexpr uint32_t kGoesIn = kMissile | kSuperMissile | kPowerBomb | kWeaponBoost | kSpiderImpulse | kPlasmaBeam;
    const HitResult answer = CBehaviorTreeAIComponent::met_hit(hit);
    return answer == HitResult::kNothing && !(hit.m_kinds & kGoesIn) ? HitResult::kNoHarm : answer;
}

void CRobotAIComponent::has_hurt(CEntity& who, const Hit& hit) {
    CBehaviorTreeAIComponent::has_hurt(who, hit);
    if (hit.m_kinds != kLaser) bumped(who, hit);
}

const StringId& CCharClassRobotAIComponent::hit_sound(uint32_t) const {
    static const StringId kOne("weapons/singleshot_metalimpact_01.wav"), kTwo("weapons/singleshot_metalimpact_02.wav"), kThree("weapons/singleshot_metalimpact_03.wav");
    return any_of({&kOne, &kTwo, &kThree});
}

void CRobotAIComponent::blocked(CEntity& by) {
    static const StringId kImpacted("bImpacted");
    CBehaviorTreeAIComponent::blocked(by);
    const CEntity* const player = game_entities().m_player.get();
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kEnemyMovement));
    if (!moves || !player) return;                   // FIX (A): without a player the original reads through null
    const Vector3 here = entity->place.place(), there = player->place.place(), &speed = moves->real_speed;
    const float x = canonical(there.x - here.x), y = canonical(there.y - here.y), z = canonical(there.z - here.z);
    if (canonical(canonical(canonical(speed.x * x) + canonical(speed.y * y)) + canonical(speed.z * z)) > 0) m_values.set(section(), kImpacted, true);
}

void CRobotAIComponent::bumped(CEntity&, const Hit&) {
    static const StringId kOne("actors/autrack/autrack_bumped_01.wav"), kOther("actors/autrack/autrack_bumped_02.wav");
    sound_of(*entity, any_of({&kOne, &kOther}), {.volume = 1, .near = 500, .far = 16000, .pitch = 1});
    const auto* const its = dynamic_cast<const CCharClassRobotAIComponent*>(own());
    if (its && !its->m_bump_effect.empty()) shared_effects().fire(its->m_bump_effect, entity->place.place(), {0, 0, 0}, entity->drift_factor, {1, 1, 1});
}

}  // namespace msr::game
