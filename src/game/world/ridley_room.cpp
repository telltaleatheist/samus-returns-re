#include "game/world/ridley_room.h"

#include "game/world/ridley_ai.h"

namespace msr::game {

std::optional<Bounds2> ridleys_room() {
    const CRidleyAIComponent* const his = ridley();
    return his ? std::optional(his->m_room) : std::nullopt;
}

}  // namespace msr::game
