// What the game's own input code (pad_reader.h, touch_device.h) asks of the console: the newest reading of the buttons, the
// sticks and the touch panel. The PC's side answers it (platform/input/pc_input.h). docs/input.md.
#pragma once
#include <cstdint>

namespace msr::game {

// The buttons' bits in a reading, as the console gives them (libctru's public hid.h names the same).
enum PadButton : uint32_t {
    kButtonA = 1u << 0,
    kButtonB = 1u << 1,
    kButtonSelect = 1u << 2,
    kButtonStart = 1u << 3,
    kButtonRight = 1u << 4,
    kButtonLeft = 1u << 5,
    kButtonUp = 1u << 6,
    kButtonDown = 1u << 7,
    kButtonR = 1u << 8,
    kButtonL = 1u << 9,
    kButtonX = 1u << 10,
    kButtonY = 1u << 11,
    kButtonZL = 1u << 14,
    kButtonZR = 1u << 15,
};

struct PadSample {
    uint32_t held = 0;
    int16_t x = 0, y = 0;                 // the Circle Pad, y up
    int16_t second_x = 0, second_y = 0;   // a New 3DS's C-stick
    uint8_t battery = 0;                  // these two come with the second stick
    bool connected = false;
};

struct TouchSample {
    uint16_t x = 0, y = 0;   // on the lower screen, 320 by 240
    bool down = false;
};

class InputSource {
public:
    virtual ~InputSource() = default;
    // 0x0051DCD0: is this a console with a second stick, ZL and ZR? Asked once, at the start.
    virtual bool has_second_stick() = 0;
    // 0x00426F04: does the second stick's own channel answer right now?
    virtual bool second_stick_answers() = 0;
    // 0x0042B488, 0x0042B630 and 0x0042B7C8: the newest reading; false when there has been none. The same one until the
    // next step.
    virtual bool newest_pad(PadSample* sample) = 0;
    virtual bool newest_pad_with_second_stick(PadSample* sample) = 0;
    virtual bool newest_touch(TouchSample* sample) = 0;
    // 0x00100480 and not 0x002FEA04: another program has the screen, so the game sees nothing pressed.
    virtual bool is_withheld() = 0;
};

extern InputSource* g_input_source;   // set before the devices start

}  // namespace msr::game
