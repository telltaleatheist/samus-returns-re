#include "game/behavior/glowfly_behaviors.h"

#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/glowfly_ai.h"

namespace msr::game {

constinit CClass CGlowflyShouldEnterBurrowCondition::s_class = a_class<CGlowflyShouldEnterBurrowCondition, CBaseCondition>("CGlowflyShouldEnterBurrowCondition");

bool CGlowflyShouldEnterBurrowCondition::holds() const {
    const auto* const ai = dynamic_cast<const CGlowflyPuzzleAIComponent*>(m_entity->way(Way::kAI));
    return ai && ai->is_past_hole();
}

}  // namespace msr::game
