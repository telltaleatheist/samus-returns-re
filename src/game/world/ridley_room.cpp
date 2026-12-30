#include "game/world/ridley_room.h"

#include "game/world/component.h"

namespace msr::game {

std::optional<Bounds2> ridleys_room() {
    log_once("The Baby Metroid doesn't go along its path in Ridley's fight: his room is his AI's, which isn't ported");
    return std::nullopt;
}

}  // namespace msr::game
