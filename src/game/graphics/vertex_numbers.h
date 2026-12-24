// The vertex program in use, and the numbers the game gives it.
#pragma once
#include <cstdint>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

// One number of a program's, found by its id when the program is loaded (0x001BDFE8, not ported). docs/graphics.md lists
// the ids.
struct ProgramNumber {
    uint8_t m_place;        // +0x02, the first of its rows, its loop or its switch
};

struct VertexShader {
    uint32_t m_switches;    // +0xA4, a bit each
};

struct MaterialLights {
    bool m_lit;             // +0xE10
};

struct VertexProgram {
    VertexShader* m_shader;     // +0x00
    MaterialLights* m_lights;   // +0x04
};

struct ProgramChoice {
    bool m_changed;             // +0x00
    VertexProgram* m_current;   // +0x18
};

extern ProgramChoice g_program_choice;   // @ 0x00764694

// `rows`: from the top one down, x to w.
void set_matrix(const ProgramNumber& number, const float (&rows)[4][4], gfx::DrawSettings& told);   // @ 0x0019395C
void set_row(const ProgramNumber& number, const float (&row)[4], gfx::DrawSettings& told);          // @ 0x001B4D24
void set_rows(const ProgramNumber& number, int count, const float (*rows)[4], gfx::DrawSettings& told);   // @ 0x001B4DB8
void set_loop(const ProgramNumber& number, uint8_t count, uint8_t first, uint8_t step, gfx::DrawSettings& told);   // @ 0x001B4D6C
void set_switch(const ProgramNumber& number, bool on);   // @ 0x001B4CF0, for the current program; told with the next draw

void tell_switches(gfx::DrawSettings& told);             // @ 0x0054BA94

}  // namespace msr::game
