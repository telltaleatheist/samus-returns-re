#include "platform/clock/step_wait.h"

#include <algorithm>
#include <cmath>

#include "platform/clock/system_tick.h"

namespace msr {

int most_shows(double refresh_hz) {
    constexpr double kOff = 0.05;   // a screen a little faster than 60 Hz has two refreshes in a step, not three
    return refresh_hz > 0 ? std::max(1, static_cast<int>(std::ceil(refresh_hz / static_cast<double>(kStepsPerSecond) - kOff))) : 1;
}

void wait_for_step(StepPacer& pacer, const StepHost& host) {
    // On a machine that is behind the next step is due at once; the last one's picture is shown first if it is for the screen.
    pacer.advance(host.now_ns());
    if (pacer.ns_to_next_step() == 0 && pacer.step_is_shown() && host.show)
        host.show();
    int shows = host.show ? most_shows(host.refresh_hz ? host.refresh_hz() : 0) : 0;
    for (;;) {
        pacer.advance(host.now_ns());
        if (pacer.take_step())
            break;
        if (shows > 0)
            --shows, host.show();
        else
            host.rest(pacer.ns_to_next_step());
    }
    set_system_tick(tick_after_steps(pacer.steps_taken()));
}

}  // namespace msr
