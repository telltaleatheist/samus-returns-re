// The game's buttons and sticks: which of its own 64-bit input numbers are held, pressed and let go, and how far each is
// pushed. docs/input.md, "Where each value comes from".
#pragma once
#include <cstdint>

#include "game/input/inputs.h"
#include "game/input/pad_reader.h"

namespace msr::game {

// FIX (A): the statuses start at 0, where the original reads memory it never set until the first reading.
// vtable 0x006E6B88
class PadDevice {
public:
    PadDevice() = default;                               // @ 0x00128A94
    void start();                                        // @ 0x005233C8
    void step();                                         // @ 0x005234B4
    bool is_held(uint64_t input) const;                  // @ 0x005CCF9C
    bool was_pressed(uint64_t input) const;              // @ 0x005CD3B0
    bool was_released(uint64_t input) const;             // @ 0x005CD15C
    float value(uint64_t input) const;                   // @ 0x005CCCFC
    void stick(float* x, float* y) const;                // @ 0x005CD71C
    void second_stick(float* x, float* y) const;         // @ 0x005CD808
    void stick_full(float* x, float* y) const;           // @ 0x005CD898
    void second_stick_full(float* x, float* y) const;    // @ 0x005CD8FC
    uint32_t pad_count() const { return 1; }             // @ 0x005CCCF4
    bool pad_is_connected(uint32_t) const { return true; }   // @ 0x00523388
    void set_enabled(bool enabled);                      // @ 0x00523358

    struct Moved {               // what a stick's axes are past, now or at the last step
        bool x = false, y = false;
    };

    uint32_t m_pad = kAnyPad;    // +0x04, the pad the menus listen to
    uint64_t m_accept = kInputA;   // +0x08
    uint64_t m_back = kInputB;     // +0x10
    bool m_flag_24 = false;      // +0x24, cleared when the device is turned on; what it is for: not checked
    bool m_enabled = true;       // +0x25

    PadReader m_reader;          // +0x28, with the game's dead zone
    PadReader m_full_reader;     // +0x68, without it
    PadStatus m_status;          // +0xA8
    ExtraPadReader m_extra_reader;        // +0xB8
    ExtraPadStatus m_extra_status;        // +0x160
    ExtraPadReader m_extra_full_reader;   // +0x178
    Moved m_stick_last;          // +0x220
    Moved m_stick;               // +0x222
    Moved m_stick_full_last;     // +0x224
    Moved m_stick_full;          // +0x226
    Moved m_second_last;         // +0x228
    Moved m_second;              // +0x22A
    Moved m_second_full_last;    // +0x22C
    Moved m_second_full;         // +0x22E
    bool m_has_second_stick = false;   // +0x230

private:
    uint32_t held() const { return m_has_second_stick ? m_extra_status.m_held : m_status.m_held; }
    uint32_t pressed() const { return m_has_second_stick ? m_extra_status.m_pressed : m_status.m_pressed; }
    uint32_t released() const { return m_has_second_stick ? m_extra_status.m_released : m_status.m_released; }
};

uint32_t buttons_of(uint64_t input);   // @ 0x005CD638: the console's bit for one input, 0 when it has none

}  // namespace msr::game
