#include "game/world/flying_drops.h"

#include "game/world/component.h"

namespace msr::game {

void fly_out(const DropAsked&) { log_once("What a creature drops isn't ported: nothing is seen of it"); }

DropDirections open_directions(const CEntity&, const Drops&) { return {}; }

}  // namespace msr::game
