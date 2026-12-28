#include "game/world/glowfly_parts.h"

#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"
#include "game/world/glowfly_ai.h"

namespace msr::game {

constinit CClass CCharClassGlowflyMovementComponent::s_class = a_class<CCharClassGlowflyMovementComponent, CCharClassEnemyMovement>("CCharClassGlowflyMovementComponent");
constinit CClass CGlowflyMovementComponent::s_class = a_class<CGlowflyMovementComponent, CEnemyMovement>("CGlowflyMovementComponent");
constinit CClass CGlowflyAnimationComponent::s_class = a_class<CGlowflyAnimationComponent, CAnimationComponent>("CGlowflyAnimationComponent");
constinit CClass CGlowflyFrozenComponent::s_class = a_class<CGlowflyFrozenComponent, CFrozenComponent>("CGlowflyFrozenComponent");

void CCharClassGlowflyMovementComponent::declare(Declare<CCharClassGlowflyMovementComponent>& d) { d.field<&CCharClassGlowflyMovementComponent::runs>("m_sRunAnim", "run"); }

void CGlowflyMovementComponent::declare(Declare<CGlowflyMovementComponent>& d) { d.function<&CGlowflyMovementComponent::set_onward_first>("SetGoingClockwise"); }

void CGlowflyMovementComponent::begin_play() {
    walk.m_onward = onward_first;
    CEnemyMovement::begin_play();
}

ActionAsked CGlowflyMovementComponent::walking_action() {
    static const StringId kPlatform("bPlatform"), kRuns("run");
    ActionAsked asked = CEnemyMovement::walking_action();
    if (shows != 2) return asked;
    bool on_platform = true;
    if (auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI))) ai->m_values.get(CAIComponent::section(), kPlatform, &on_platform);
    const auto* const own = dynamic_cast<const CCharClassGlowflyMovementComponent*>(its);
    asked.name = on_platform && !action_has(*entity, "Attack") ? its->walking_front : own ? own->runs : kRuns;
    return asked;
}

void CGlowflyAnimationComponent::declare(Declare<CGlowflyAnimationComponent>& d) { d.told<&CGlowflyAnimationComponent::set_default_loop>("SetDefaultLoop", "s"); }

HitResult CGlowflyFrozenComponent::hit(Hit& hit) {
    const auto* const ai = dynamic_cast<const CGlowflyAIComponent*>(entity->way(Way::kAI));
    return ai && ai->m_bursts ? HitResult::kCannotBeHurt : CFrozenComponent::hit(hit);
}

}  // namespace msr::game
