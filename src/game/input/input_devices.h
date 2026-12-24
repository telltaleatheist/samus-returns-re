// The game's devices and their step, once a frame, before the logic.
#pragma once
#include <cstdint>

#include "game/input/pad_device.h"
#include "game/input/touch_device.h"

namespace msr::game {

// What the original also has room for, and this console never fills, is a third device at +0x04: only the free camera asks
// for it (0x002D4AFC).
struct InputDevices {
    void start();                              // @ 0x00113654
    void set_enabled(bool enabled);            // @ 0x0013C4F8

    PadDevice m_pad;                           // +0x00, pointers there
    TouchDevice m_touch;                       // +0x0C
    void (*m_hand_out)() = nullptr;            // +0x14
    void (*m_record)() = nullptr;              // +0x18
    bool m_enabled = true;                     // +0x1C
};

extern InputDevices* g_input_devices;   // @ 0x0076F300

void connect_input_queue();         // @ 0x001107A4: the queue takes part in the step
void step_input(float delta);       // @ 0x001136C4

}  // namespace msr::game
