// What the nodes share whose creatures steer along ways that they find: Area 10's Metroids and the Baby.
#pragma once
#include "game/world/ai_steering.h"

namespace msr::game {

CAINavigationComponent* goes_by(const CEntity* entity);                // null without an AI, too
// Its navigation's, while that is the one that it goes by.
const SteeringMode* steering_of(const CAINavigationComponent& navigation);
NavigationOrder to_stand(CEntity& entity);                             // where it is, and to look where it looks
bool goes_through_blocks(const CEntity* entity);                       // its AI's settings say so

}  // namespace msr::game
