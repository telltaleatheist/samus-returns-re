// The original's rand and srand. Addresses are code.bin's, USA version 0.
#pragma once
#include <cstdint>

namespace msr::crt {

inline constexpr int32_t kRandomMax = 0x7FFFFFFF;

// There is one sequence for the whole program: the engine's 280 calls and Lua's math.random all take their numbers from
// it. So the order of the calls matters: one call more, fewer or earlier than the original's changes every number after.

// rand @ 0x00103580 (Thumb): 0 to kRandomMax.
int32_t random();

// srand @ 0x00101000 (Thumb). The C library seeds with 1 at the start (0x0010102C).
void seed_random(uint32_t seed);

}  // namespace msr::crt
