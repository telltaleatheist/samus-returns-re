// Loading a level: the order of it all. docs/level-loading.md, section 1. What each step does is behind level_loading_steps.h.
#pragma once

namespace msr::game {

class GameObject;
struct ScenarioRequest;

// The whole of it, within one step of the game. `request` is the game's own. @ 0x00116450
void load_scenario(const ScenarioRequest& request);
// The level's files, the first sub-area, and what the scripts do with the new level. Ends at once when the game's +0x1378 is set. @ 0x00130790
void read_scenario_files(GameObject& game);
void start_scenario(GameObject& game);   // @ 0x0012F9F0

}  // namespace msr::game
