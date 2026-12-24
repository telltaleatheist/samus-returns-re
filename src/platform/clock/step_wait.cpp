#include "platform/clock/step_wait.h"

#include "platform/clock/system_tick.h"

namespace msr {

void wait_for_step(StepPacer& pacer, const StepHost& host) {
    for (;;) {
        pacer.advance(host.now_ns());
        if (pacer.take_step())
            break;
        if (!host.show_again || !host.show_again())
            host.rest(pacer.ns_to_next_step());
    }
    set_system_tick(tick_after_steps(pacer.steps_taken()));
}

}  // namespace msr
