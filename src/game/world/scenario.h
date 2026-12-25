// The level that is loaded: which, the actors that its list puts in it, and what of them is turned on. docs/scenario.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/data/pack_files.h"
#include "game/world/scenario_entities.h"

namespace msr::data {
class FileReader;
}

namespace msr::game {

class ActorClasses;

// Only what ported code needs of the original's CScenario, 0x54C bytes. Its walls and its camera's shapes: level_shapes.h.
class Scenario : public ScenarioEntities {
 public:
    Scenario(EntityLists& of_game, const StringId& level, const StringId& name) : ScenarioEntities(of_game), m_level(level), m_name(name) {}   // @ 0x00158614
    // Everything is taken out of it, and its actors are deleted when the lists are settled, which outlive it. @ 0x0059E5BC, 0x00158234, 0x00158518
    ~Scenario();

    // Makes the actors of the level's list (.bmsld). FIX (A): false for a damaged file, of which the actors before the damage stay.
    // @ 0x001668C8, but for what docs/scenario.md says
    bool read_actors(data::Bytes file, ActorClasses& classes);

    StringId m_level;                    // +0x008
    StringId m_name;                     // +0x00C
    float m318[4]{};                     // +0x318, of the list; what for: not known
    List<CCharClass*> m_classes;         // +0x52C, the actor files that its actors use

 private:
    CEntity* read_actor(data::FileReader& from, ActorClasses& classes);   // null for a file that isn't there. @ 0x0018A560, with 0x001AC918
    CCharClass* use(const StringId& name, ActorClasses& classes);         // counted as used once by the scenario. @ 0x001BB5E0
};

}  // namespace msr::game
