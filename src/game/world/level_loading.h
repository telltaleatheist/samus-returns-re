// Loading a level: the order of it all. docs/level-loading.md, section 1. What each step does is behind level_loading_steps.h.
#pragma once
#include <cstdint>

namespace msr {
class String;
}

namespace msr::game {

class GameObject;
struct ScenarioRequest;

// The whole of it, within one step of the game. `request` is the game's own. @ 0x00116450
void load_scenario(const ScenarioRequest& request);
// The level's files, the first sub-area, and what the scripts do with the new level. Ends at once when the game's +0x1378 is set. @ 0x00130790
void read_scenario_files(GameObject& game);
void start_scenario(GameObject& game);   // @ 0x0012F9F0
// What the next level doesn't find: the volatile blackboard and the scripts of the level before. Going back to a checkpoint keeps both. @ 0x00132764, 0x00132C94, 0x00132CF4
void forget_level_before(GameObject& game, const String& scenario);
// Under which name the blackboards have what belongs to the level; "" without a level. 0x001ED424, 0x001BB780
uint32_t section_of_level();

}  // namespace msr::game
