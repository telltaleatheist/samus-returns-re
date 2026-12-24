// The game's clock: every system takes its time from here. docs/main-loop.md, "Time"; docs/timing.md.
#pragma once
#include <cstdint>

namespace msr::game {

// @ 0x0019E1E8. The system tick (svc 0x28) in microseconds.
uint64_t system_time_us();

// @ 0x001408F0. The step the original is made for; collision uses it whatever the measured one is.
constexpr float nominal_step() { return 0x1.111112p-5f; }   // 1/30, at 0x001408F8

// Where a step's length comes from: ours is always kFixed. kMeasured is the original's way, kept for the tests.
enum class StepLength { kFixed, kMeasured };

class GameClock {
public:
    static constexpr uint32_t k3dsSize = 0x40;

    GameClock();                                    // @ 0x00113818
    void restart();                                 // @ 0x001137D4
    void step(float game_speed, StepLength length);   // @ 0x0013C608
    float elapsed_seconds() const;                  // @ 0x0012C7F8: since the last step, without the cap or the game's speed
    float seconds_since_start() const;              // @ 0x001BD4FC
    uint32_t ms_since_start() const;                // @ 0x0017AB90

    uint64_t m_start;           // +0x00, all times in microseconds
    uint64_t m_previous;        // +0x08
    uint64_t m_now;             // +0x10
    uint64_t m_elapsed;         // +0x18
    float m_previous_total;     // +0x20
    float m_total;              // +0x24, game time in seconds
    float m_delta;              // +0x28, the step's length in seconds
    float m_next_delta;         // +0x2C, above 0: the next step's length, taken once and as it is
    uint64_t m_shortest_ms;     // +0x30, a step waits until more than this has passed
    bool m_fixed_step_time;     // +0x38, "FixedStepTime": caps the length at 1/30 s, not 0.1 s
};

extern GameClock* g_clock;      // @ 0x0076F368
extern uint32_t g_step_count;   // @ 0x007049FC

}  // namespace msr::game
