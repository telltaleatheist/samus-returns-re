// When the game's logic steps are due, and which of them are shown. It only does sums on the times it is given: it reads no
// clock and never waits (that is step_wait.h). docs/main-loop.md, "Pacing".
#pragma once
#include <cstdint>

namespace msr {

constexpr uint64_t kStepsPerSecond = 30;
constexpr uint64_t kMostStepsOwed = 3;            // 100 ms: what a stall leaves to catch up
constexpr uint64_t kHeadStartNs = 4'000'000;      // keeps the steps' due times away from the screen's refreshes

class StepPacer {
public:
    // The time now, in nanoseconds from any start. The first call only starts the count. A time before the last one counts
    // as no time.
    void advance(uint64_t now_ns);

    // Takes the next step if one is due.
    bool take_step();

    // Whether the picture of the step just taken is for the screen: not when another step is already due, unless the
    // machine is so slow that this would leave nothing to see.
    bool step_is_shown() const { return m_shown; }

    uint64_t steps_taken() const { return m_steps; }
    uint64_t ns_to_next_step() const;   // 0 when one is due

private:
    // Time is kept in units of 1/30 ns, so that a step is a whole number of them and nothing drifts.
    static constexpr uint64_t kStep = 1'000'000'000;
    static constexpr uint64_t kHeadStart = kHeadStartNs * kStepsPerSecond;

    uint64_t m_last_ns = 0;
    uint64_t m_owed = kHeadStart;
    uint64_t m_steps = 0;
    uint64_t m_unshown = 0;   // steps in a row whose picture wasn't for the screen
    bool m_started = false;
    bool m_shown = true;
};

}  // namespace msr
