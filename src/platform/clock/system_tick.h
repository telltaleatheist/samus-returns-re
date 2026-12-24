// What the game reads where it read the 3DS's tick counter (svc 0x28): a count that moves by whole logic steps and never by
// the PC's clock. docs/main-loop.md, "Time".
#pragma once
#include <cstdint>

namespace msr {

constexpr uint64_t kTicksPerSecond = 268111856;   // the 3DS's; the game turns ticks into time by it (0x0019E1E8)

uint64_t system_tick();
void set_system_tick(uint64_t tick);

// The tick after `steps` steps of 1/30 s, rounded down: 30 steps are exactly a second of ticks.
uint64_t tick_after_steps(uint64_t steps);

}  // namespace msr
