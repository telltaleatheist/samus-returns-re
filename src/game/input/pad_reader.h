// The console library's reading of the buttons and the sticks, as this game has it: what was pressed and let go since the
// last reading, and a stick's dead zone and limit. docs/input.md, "Where each value comes from".
#pragma once
#include <cstdint>

#include "game/input/input_source.h"

namespace msr::game {

// A stick's dead zone and limit.
class StickClamp {
public:
    enum Shape : uint8_t { kCircle, kCross, kSquareInCircle };   // the game only uses kCircle

    void set_range(int least, int most);            // @ 0x0014E9F8, for the shape it has
    void keep_in_bounds();                          // @ 0x00426D80
    void apply(int16_t* x, int16_t* y) const;       // @ 0x00426DCC
    float fraction(int position) const;             // @ 0x00426D04: of the travel; 1 at most, but nothing stops it below -1

    int16_t m_circle_least = 40;    // +0x00
    int16_t m_cross_least = 36;     // +0x02
    int16_t m_square_least = 40;    // +0x04
    int16_t m_circle_most = 145;    // +0x06
    int16_t m_cross_most = 145;     // +0x08
    int16_t m_square_most = 145;    // +0x0A
    uint8_t m_shape = kCircle;      // +0x0C
};

// The clamps themselves: the stick's distance past `least`, up to `most`.
void clamp_in_circle(int16_t* x, int16_t* y, int least, int most);             // @ 0x0042B0F4
void clamp_in_cross(int16_t* x, int16_t* y, int least, int most);              // @ 0x0042AFF0
void clamp_in_square(int16_t* x, int16_t* y, int least, int most);             // @ 0x0042B1D8

struct PadStatus {
    uint32_t m_held = 0;        // +0x00
    uint32_t m_pressed = 0;     // +0x04, held now and not at the last reading
    uint32_t m_released = 0;    // +0x08
    int16_t m_x = 0;            // +0x0C, clamped
    int16_t m_y = 0;            // +0x0E
};

struct ExtraPadStatus {
    int16_t m_x = 0;            // +0x00
    int16_t m_y = 0;            // +0x02
    int16_t m_second_x = 0;     // +0x04
    int16_t m_second_y = 0;     // +0x06
    uint32_t m_held = 0;        // +0x08
    uint32_t m_pressed = 0;     // +0x0C
    uint32_t m_released = 0;    // +0x10
    uint8_t m_battery = 0;      // +0x14
    uint8_t m_connected = 0;    // +0x15
};

// SELECT counts as START, in all three: the library does that unless a program asks for SELECT, and this one never does.
void merge_select_into_start(uint32_t* held, uint32_t* pressed, uint32_t* released);   // @ 0x0042B3B0, 0x0042B3A4

class PadReader {
public:
    bool read(PadStatus* status);                                                  // @ 0x004270A8
    float fraction(int position) const { return m_clamp.fraction(position); }      // @ 0x004271D8
    void set_range(int least, int most) { m_clamp.set_range(least, most); }        // @ 0x0014E9F0

    uint32_t m_last_held = 0;   // +0x08
    StickClamp m_clamp;         // +0x0C
    uint8_t m_first = 1;        // +0x30, the first reading presses nothing
};

// The same for a console with a second stick, ZL and ZR.
class ExtraPadReader {
public:
    bool read(ExtraPadStatus* status);                                                     // @ 0x00426A58
    float fraction(int position) const { return m_clamp.fraction(position); }              // @ 0x00426CFC
    float second_fraction(int position) const { return m_second_clamp.fraction(position); }
    void set_shape(StickClamp::Shape shape);                                               // @ 0x00426C2C
    void set_range(int least, int most);                                                   // @ 0x00426C00

    StickClamp m_second_clamp;  // +0x08
    StickClamp m_clamp;         // +0x2C
    uint32_t m_last_held = 0;   // +0x54
    PadReader m_plain;          // +0x58, read while the second stick's channel doesn't answer
    uint8_t m_first = 1;        // +0x98
};

}  // namespace msr::game
