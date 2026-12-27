// The husks that Metroids left as they shed their skin, from a script's list: where each lies, whether the Metroid near it was met, and the one that shines to show
// where the next Metroid is. docs/husks.md.
#pragma once
#include <deque>

#include "game/base/string.h"

namespace msr::script {
struct Properties;
}

namespace msr::game {

class Blackboard;

struct Husk {
    static constexpr uint32_t k3dsSize = 0x40;
    String map;         // +0x00
    String place;       // +0x14, "sSG" to the scripts: the group that its Metroid comes from
    String name;        // +0x28, the entity's, and what a save knows it by
    bool m3C = false;   // +0x3C, its Metroid was met
};

// The list at 0x0076F278. A deque, as g_husk_in_use points into it.
extern std::deque<Husk> g_husks;
extern Husk* g_husk_in_use;                        // +0x984, null: none

void add_husk(const script::Properties& fields);   // @ 0x00335D80
// None was met, and none shines. @ 0x00163BF4
void clear_husk_flags();
void take_husks_back(Blackboard& from);            // @ 0x0014A93C
void keep_husks(Blackboard& to);                   // @ 0x001A89C8
// A Metroid from the group `place` is met in the level `map`: its husk has nothing more to show. @ 0x003355D8, but for the lower screen's map (0x0050FF9C)
void meet_metroid_of_husk(Blackboard& now, const char* map, const char* place);

// In level_loading_steps.cpp: its effect, on or off. Nothing while the level hasn't got it. @ 0x00179E9C
void light_husk(const Husk& husk, bool on, bool restarts);

}  // namespace msr::game
