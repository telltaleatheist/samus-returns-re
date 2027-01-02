// A level is taken down: the order of it all. docs/level-loading.md, section 4. What each step does is behind level_loading_steps.h.
#pragma once
#include <cstdint>

namespace msr::game {

class GameObject;

// What goes with the level, as bits.
inline constexpr uint32_t kWithEntities = 1, kWithVolatileBoard = 2, kWithScripts = 4, kWithPlayers = 8;

// As another level is loaded. @ 0x00132594
void leave_scenario(GameObject& game);
// With a level or without one. @ 0x001329FC
void take_level_down(GameObject& game, uint32_t with);

}  // namespace msr::game
