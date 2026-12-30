// The room of Ridley's fight, which his AI knows. docs/baby.md, "In Ridley's fight"
#pragma once
#include <optional>

#include "game/collision/boxes.h"

namespace msr::game {

// None: the last boss that came out isn't Ridley. Left out: the original takes +0xA90 to +0xA9C of his AI, which isn't ported (0x001208B0, 0x0034A990), so there is never one, and the log says so once.
std::optional<Bounds2> ridleys_room();

}  // namespace msr::game
