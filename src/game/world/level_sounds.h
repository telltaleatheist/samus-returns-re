// What a level's .bmsnd puts in it: sounds that stand in places, and areas with a sound or music of their own. docs/placed-sounds.md
#pragma once
#include "game/data/pack_files.h"

namespace msr::game {

class EntityLists;
class Scenario;

// Each of them is an entity of the scenario's. FIX (A): false for a damaged file, of which what comes before the damage stays. @ 0x00168444
bool read_level_sounds(data::Bytes file, EntityLists& lists, Scenario& to);

}  // namespace msr::game
