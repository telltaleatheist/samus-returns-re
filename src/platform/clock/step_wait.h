// The wait between logic steps, in place of the original's (docs/main-loop.md, "Pacing").
#pragma once
#include <cstdint>
#include <functional>

#include "platform/clock/step_pacer.h"

namespace msr {

// The PC's side of the wait, as functions, so that a test can give a made-up clock and nothing sleeps.
struct StepHost {
    std::function<uint64_t()> now_ns;
    std::function<void(uint64_t ns)> rest;   // sleeps about this long
    std::function<void()> show;              // shows the last picture, and may wait for the screen's refresh. May be empty
    std::function<double()> refresh_hz;      // the screen's; 0 when showing doesn't wait for it. May be empty
};

// How often a step's picture is shown at most: as often as the screen can refresh before the next step, whether or not
// showing really waits for that.
int most_shows(double refresh_hz);

// Returns when the next step is due, with the step taken and the system tick moved to it.
void wait_for_step(StepPacer& pacer, const StepHost& host);

}  // namespace msr
