// What listens for input, and the messages it is given (input_queue.h).
#pragma once
#include <cstdint>

#include "game/input/inputs.h"

namespace msr::game {

enum class InputEvent : uint8_t { kPressed = 1, kHeld = 2, kReleased = 3 };

struct InputMessage {
    uint64_t m_input = 0;       // +0x00
    InputEvent m_event{};       // +0x08
    float m_time = 0.0f;        // +0x0C, the clock's m_total
    float m_value = 0.0f;       // +0x10
    uint32_t m_pad = kAnyPad;   // +0x14
};

struct InputListener {
    // +0x00 not kept, 20 bytes: the listener's name, which nothing here uses
    void take(const InputMessage& message);   // @ 0x001494E0

    static constexpr uint32_t kMostMessages = 120;
    uint32_t m_inputs = 0;                    // +0x14, the inputs it wants
    bool m_hears_when_paused = false;         // +0x18
    InputMessage m_messages[kMostMessages];   // +0x20
    uint32_t m_count = 0;                     // +0xB60; whoever reads the messages sets it back to 0
    int32_t m_deaf_steps = 0;                 // +0xB64, steps in which it hears nothing yet
};

}  // namespace msr::game
