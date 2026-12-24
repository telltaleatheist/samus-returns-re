#include "platform/clock/system_tick.h"

#include <atomic>

#include "platform/clock/step_pacer.h"

namespace msr {
namespace {

std::atomic<uint64_t> g_tick = 0;

}  // namespace

uint64_t system_tick() {
    return g_tick;
}

void set_system_tick(uint64_t tick) {
    g_tick = tick;
}

uint64_t tick_after_steps(uint64_t steps) {
    return steps / kStepsPerSecond * kTicksPerSecond + steps % kStepsPerSecond * kTicksPerSecond / kStepsPerSecond;
}

}  // namespace msr
