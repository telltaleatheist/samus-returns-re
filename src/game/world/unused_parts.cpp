#include "game/world/unused_parts.h"

#include "game/reflection/declare.h"

namespace msr::game {

constinit CClass CCharClassDummyAIComponent::s_class = a_class<CCharClassDummyAIComponent, CCharClassAIComponent>("CCharClassDummyAIComponent");
constinit CClass CCharClassSpittleComponent::s_class = a_class<CCharClassSpittleComponent, CCharClassComponent>("CCharClassSpittleComponent");

}  // namespace msr::game
