// The husks that scripts list at the start: where each lies, and a flag kept with the saved game.
#pragma once
#include <vector>

#include "game/base/string.h"

namespace msr::script {
struct Properties;
}

namespace msr::game {

// One entry of the list at 0x0076F278.
struct Husk {
    static constexpr uint32_t k3dsSize = 0x40;
    String map;         // +0x00
    String place;       // +0x14, "sSG" to the scripts
    String name;        // +0x28, which the saved data knows it by (0x0014A93C)
    bool m3C = false;   // +0x3C, read from the saved data
};

extern std::vector<Husk> g_husks;
void add_husk(const script::Properties& fields);   // @ 0x00335D80
// Takes the flag of each one back. @ 0x00163BF4, without what it does to the entity at the list's +0x984, which nothing sets here
void clear_husk_flags();

}  // namespace msr::game
