// The touch panel, as the game reads it. docs/input.md, "Where each value comes from".
#pragma once
#include <cstdint>

namespace msr::game {

// FIX (A): starts at 0, where the original reads memory it never set at the first step.
// vtable 0x006E6B58
class TouchDevice {
public:
    void step();                               // @ 0x005231C8
    bool is_touched() const { return m_down != 0; }   // @ 0x005CCC80
    void position(float* x, float* y) const;   // @ 0x005CCC90: leaves them alone while nothing touches

    uint16_t m_x = 0;            // +0x08, on the lower screen
    uint16_t m_y = 0;            // +0x0A
    uint8_t m_down = 0;          // +0x0C
    uint16_t m_last_x = 0;       // +0x10
    uint16_t m_last_y = 0;       // +0x12
    uint8_t m_last_down = 0;     // +0x14
    float m_drag_x = 0.0f;       // +0x18, how far the pen moves in a step, smoothed; right is negative
    float m_drag_y = 0.0f;       // +0x1C, down is negative
};

}  // namespace msr::game
