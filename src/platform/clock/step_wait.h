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
    // Shows the last picture again and returns true after the screen's next refresh; false when there is no screen to wait
    // for. May be empty.
    std::function<bool()> show_again;
};

// Returns when the next step is due, with the step taken and the system tick moved to it.
void wait_for_step(StepPacer& pacer, const StepHost& host);

}  // namespace msr
