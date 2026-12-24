// The game's main thread, on the PC: what the original's main does (0x00108E1C), as far as it is ported.
#pragma once
#include <cstdint>

namespace msr {

struct RunResult {
    uint32_t frames;
    float game_seconds;   // the game clock's total
};

// Runs the main loop for `frames` frames, at the speed the game runs, on the calling thread.
RunResult run_game(uint32_t frames);

}  // namespace msr
