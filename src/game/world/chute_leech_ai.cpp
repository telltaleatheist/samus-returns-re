#include "game/world/chute_leech_ai.h"

#include "game/reflection/declare.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"

namespace msr::game {

constinit CClass CCharClassChuteLeechAIComponent::s_class = a_class<CCharClassChuteLeechAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassChuteLeechAIComponent");
constinit CClass CChuteLeechAIComponent::s_class = a_class<CChuteLeechAIComponent, CBehaviorTreeAIComponent>("CChuteLeechAIComponent");

// A blow is a hit to it, and it dies of that as of one in time.
Struck CCharClassChuteLeechAIComponent::struck(const CEntity& own) const {
    if (is_frozen(own)) return m_struck_frozen;
    if (auto* const life = dynamic_cast<CEnemyLifeComponent*>(own.way(Way::kEnemyLife))) life->m_died_specially = true;
    return Struck::kImpact;
}

}  // namespace msr::game
