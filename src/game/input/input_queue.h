// The game's view of its input: what the devices gave this step, handed as messages to everything that listens for it.
// docs/input.md, "Messages".
#pragma once
#include <cstdint>
#include <vector>

#include "game/input/pad_device.h"

namespace msr::game {

enum class InputEvent : uint8_t { kPressed = 1, kHeld = 2, kReleased = 3 };

struct InputMessage {
    uint64_t m_input;       // +0x00
    InputEvent m_event;     // +0x08
    float m_time;           // +0x0C, the clock's m_total
    float m_value;          // +0x10
    uint32_t m_pad;         // +0x14
};

// The first 0x14 bytes, a text in every listener, aren't used here.
struct InputListener {
    void take(const InputMessage& message);   // @ 0x001494E0

    static constexpr uint32_t kMostMessages = 120;
    uint32_t m_inputs = 0;                    // +0x14, the inputs it wants
    bool m_hears_when_paused = false;         // +0x18
    InputMessage m_messages[kMostMessages];   // +0x20
    uint32_t m_count = 0;                     // +0xB60; whoever reads the messages sets it back to 0
    int32_t m_deaf_steps = 0;                 // +0xB64, steps in which it hears nothing yet
};

class InputQueue {
public:
    void listen(InputListener* listener);                          // @ 0x00122150
    void stop_listening(InputListener* listener, bool forget);     // @ 0x00122208: forget what it hasn't read, too
    void record(const PadDevice& pad);                             // @ 0x00135D04
    void hand_out();                                               // @ 0x00135EFC

    struct Record {
        uint32_t m_held = 0;        // +0x00
        uint32_t m_released = 0;    // +0x04
        uint32_t m_pressed = 0;     // +0x08
        float m_values[30] = {};    // +0x0C
        uint32_t m_pad = kAnyPad;   // +0x84
    };

    static constexpr uint32_t kMostRecords = 60;
    std::vector<InputListener*> m_listeners;   // +0x04, a linked list there, in the order they came
    Record m_records[kMostRecords];            // +0x18
    uint32_t m_count = 0;                      // +0x1FF8
    bool m_enabled = true;                     // +0x1FFC
    bool m_was_paused = false;                 // +0x2008

private:
    void add_record(const PadDevice& pad, uint32_t which);
};

extern InputQueue* g_input_queue;   // @ 0x0076F298

}  // namespace msr::game
