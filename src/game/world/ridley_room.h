// The room of Ridley's fight, which his AI knows. docs/baby.md, "In Ridley's fight"
#pragma once
#include <optional>

#include "game/collision/boxes.h"

namespace msr::game {

std::optional<Bounds2> ridleys_room();               // none: the last boss that came out isn't Ridley

}  // namespace msr::game
