#include "platform/clock/step_pacer.h"

#include <algorithm>

namespace msr {

void StepPacer::advance(uint64_t now_ns) {
    const uint64_t passed = m_started && now_ns > m_last_ns ? now_ns - m_last_ns : 0;
    m_started = true;
    m_last_ns = std::max(m_last_ns, now_ns);
    constexpr uint64_t kMost = kMostStepsOwed * kStep + kHeadStart;
    // Compared before multiplying, which a very long time would overflow.
    m_owed = passed >= kMost / kStepsPerSecond ? kMost : std::min(m_owed + passed * kStepsPerSecond, kMost);
}

bool StepPacer::take_step() {
    if (m_owed < kStep)
        return false;
    m_owed -= kStep;
    ++m_steps;
    m_shown = m_owed < kStep || m_unshown + 1 >= kMostStepsOwed;
    m_unshown = m_shown ? 0 : m_unshown + 1;
    return true;
}

uint64_t StepPacer::ns_to_next_step() const {
    return m_owed >= kStep ? 0 : (kStep - m_owed + kStepsPerSecond - 1) / kStepsPerSecond;
}

}  // namespace msr
