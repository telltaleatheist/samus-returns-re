// The vertex program in use, and the numbers the game gives it.
#pragma once
#include <cstdint>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

struct PixelSettings;

// Something a program is given by name: one of its inputs, a row, a loop or a switch. docs/graphics.md lists the ids that
// stand for the names.
struct ProgramNumber {
    static constexpr uint32_t k3dsSize = 8;
    enum Kind : uint8_t { kInput = 1, kRow, kLoop, kSwitch };

    uint8_t m_kind;         // +0x01
    uint8_t m_place;        // +0x02, the first of its rows, its loop, its switch or its input
    uint8_t m_last;         // +0x03
    const char* m_name;     // +0x04, null: the program has no such thing
};

struct VertexShader {
    const char* m_file;     // +0x10, its file's name without folder and ending; the original has what the file holds here
    // +0xA0 not kept, 4 bytes: how the chip starts it
    uint32_t m_switches;    // +0xA4, a bit each
    ProgramNumber m_inputs[9];   // +0x33C, by what they are: VertexFormat's order
};

struct VertexProgram {
    VertexShader* m_shader;      // +0x00
    PixelSettings* m_pixels;     // +0x04
};

struct ProgramChoice {
    bool m_changed;                    // +0x00
    const VertexProgram* m_current;    // +0x18
};

extern ProgramChoice g_program_choice;   // @ 0x00764694
void restart_program();                  // @ 0x0054B478, no program is in use

// `rows`: from the top one down, x to w.
void set_matrix(const ProgramNumber& number, const float (&rows)[4][4], gfx::DrawSettings& told);   // @ 0x0019395C
void set_row(const ProgramNumber& number, const float (&row)[4], gfx::DrawSettings& told);          // @ 0x001B4D24
void set_rows(const ProgramNumber& number, int count, const float (*rows)[4], gfx::DrawSettings& told);   // @ 0x001B4DB8
void set_loop(const ProgramNumber& number, uint8_t count, uint8_t first, uint8_t step, gfx::DrawSettings& told);   // @ 0x001B4D6C
void set_switch(const ProgramNumber& number, bool on);   // @ 0x001B4CF0, for the current program; told with the next draw

void tell_switches(gfx::DrawSettings& told);             // @ 0x0054BA94

}  // namespace msr::game
