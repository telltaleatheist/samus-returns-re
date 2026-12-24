// The balance file: the values the cartridge ships for the tunables. docs/reflection.md, "Tunables".
#pragma once
#include "game/data/pack_files.h"
#include "game/file/devices.h"

namespace msr::game {

// Gives every tunable its defaults, then what system/tunables/tunables.bmtun has for it. False when the file is missing or
// damaged: the defaults stay then. @ 0x00133C60
bool load_tunables(const file::Registry& devices);

// The second half. Takes all of a file or nothing.
bool apply_balance(data::Bytes file);

}  // namespace msr::game
