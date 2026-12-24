#include "game/engine/game_clock.h"

#include "crt/arm_float.h"
#include "platform/clock/system_tick.h"

namespace msr::game {

using crt::canonical;

GameClock* g_clock = nullptr;
uint32_t g_step_count = 0;

namespace {

constexpr float kNoNextDelta = -1.0f;        // 0x0011387C, 0x00113814, 0x0013C72C
constexpr float kSecondsPerUs = 0x1.0c6f7ap-20f;   // 1e-6, at 0x0013C730, 0x0012C81C, 0x001BD528
constexpr float kLongestStep = 0x1.99999ap-4f;     // 0.1, at 0x0013C724
constexpr float kLongestFixedStep = 0x1.111112p-5f;   // 1/30, at 0x0013C720

}  // namespace

// The original multiplies by nanoseconds per tick with 32 bits after the point, then divides by 1000, both signed.
uint64_t system_time_us() {
    constexpr uint64_t kWhole = 3, kFraction = 0xBAD34AEE;   // 0x0019E2AC: 1e9 / 268111856
    const uint64_t tick = system_tick();
    const uint64_t low = tick & 0xFFFFFFFF, high = static_cast<uint64_t>(static_cast<int64_t>(tick) >> 32);
    const uint64_t ns = (low * kFraction >> 32) + low * kWhole + high * kFraction + (high * kWhole << 32);
    return static_cast<uint64_t>(static_cast<int64_t>(ns) / 1000);
}

GameClock::GameClock()
    : m_start(0), m_previous(0), m_now(0), m_elapsed(0), m_previous_total(0.0f), m_total(0.0f), m_delta(0.0f),
      m_next_delta(kNoNextDelta), m_shortest_ms(0), m_fixed_step_time(false) {}

void GameClock::restart() {
    m_delta = 0.0f;
    m_next_delta = kNoNextDelta;
    m_elapsed = 0;
    m_now = m_previous = m_start = system_time_us();
}

void GameClock::step(float game_speed, StepLength length) {
    m_previous = m_now;
    m_elapsed = 0;
    do {
        m_now = system_time_us();
        m_elapsed = m_now - m_previous;
        const float longest = m_fixed_step_time ? kLongestFixedStep : kLongestStep;
        if (m_next_delta > 0.0f) {
            m_delta = m_next_delta;
            m_next_delta = kNoNextDelta;
        } else {
            // FIX (A): a step is 1/30 s, not what was measured.
            float seconds = length == StepLength::kFixed ? nominal_step() : static_cast<float>(m_elapsed) * kSecondsPerUs;
            if (seconds > longest)
                seconds = longest;
            m_delta = canonical(seconds * game_speed);
        }
        // FIX (A): the wait between steps is ours (docs/main-loop.md), so a fixed step never waits here.
    } while (length == StepLength::kMeasured && m_shortest_ms >= m_elapsed / 1000);
    m_previous_total = m_total;
    m_total = canonical(m_total + m_delta);
    ++g_step_count;
}

float GameClock::elapsed_seconds() const {
    return static_cast<float>(m_elapsed) * kSecondsPerUs;
}

float GameClock::seconds_since_start() const {
    return static_cast<float>(system_time_us() - m_start) * kSecondsPerUs;
}

uint32_t GameClock::ms_since_start() const {
    return static_cast<uint32_t>((system_time_us() - m_start) / 1000);
}

}  // namespace msr::game
