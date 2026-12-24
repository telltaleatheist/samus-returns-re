// The game's main thread, on the PC: what the original's main does (0x00108E1C), as far as it is ported.
#pragma once
#include <cstdint>

#include "game/file/devices.h"
#include "platform/input/pc_input.h"

namespace msr {

struct RunResult {
    uint32_t frames;
    float game_seconds;   // the game clock's total
};

// Runs the main loop for `frames` frames, at the speed the game runs, on the calling thread, which
// must be the program's first (SDL's events come there). The game's scripts come out of `files`.
RunResult run_game(uint32_t frames, PcInput& input, const file::Registry& files);

}  // namespace msr
