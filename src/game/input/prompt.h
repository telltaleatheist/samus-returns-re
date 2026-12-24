// A question on the screen that something waits for an answer to: who asked is told in the next frame, before the input.
#pragma once
#include <cstdint>

namespace msr::game {

struct Prompt {
    enum State : uint8_t { kWaiting = 0, kDropped = 2, kAnswered = 3, kAnsweredToo = 4 };
    using Answered = void (*)(void* asker, int zero);

    void step();                    // @ 0x00113760

    bool m_shown = false;           // +0x00
    void* m_asker = nullptr;        // +0x0C
    Answered m_answered = nullptr;  // +0x10
    uint8_t m_state = kWaiting;     // +0x50
};

extern Prompt* g_prompt;   // @ 0x0076F308

void step_prompt(float delta);

}  // namespace msr::game
