#include "game/graphics/vertex_numbers.h"

namespace msr::game {

ProgramChoice g_program_choice;

void restart_program() {
    g_program_choice.m_changed = true;
    g_program_choice.m_current = nullptr;
}

namespace {

void tell_row(int place, const float (&row)[4], gfx::ProgramNumbers& numbers) {
    if (place >= 96)   // FIX (A): there are 96
        return;
    for (int i = 0; i < 4; ++i)
        numbers.rows[place][i] = row[i];
    numbers.rows_changed[place / 32] |= 1u << place % 32;
}

}  // namespace

void set_matrix(const ProgramNumber& number, const float (&rows)[4][4], gfx::DrawSettings& told) { set_rows(number, 4, rows, told); }

void set_row(const ProgramNumber& number, const float (&row)[4], gfx::DrawSettings& told) { tell_row(number.m_place, row, told.numbers); }

void set_rows(const ProgramNumber& number, int count, const float (*rows)[4], gfx::DrawSettings& told) {
    for (int i = 0; i < count; ++i)
        tell_row(number.m_place + i, rows[i], told.numbers);
}

void set_loop(const ProgramNumber& number, uint8_t count, uint8_t first, uint8_t step, gfx::DrawSettings& told) {
    uint8_t (&loop)[3] = told.numbers.loops[number.m_place & 3];
    loop[0] = count;
    loop[1] = first;
    loop[2] = step;
    told.numbers.loops_changed = static_cast<uint8_t>(told.numbers.loops_changed | 1 << (number.m_place & 3));
}

void set_switch(const ProgramNumber& number, bool on) {
    uint32_t& switches = g_program_choice.m_current->m_shader->m_switches;
    switches = (switches & ~(1u << number.m_place)) | static_cast<uint32_t>(on) << number.m_place;
}

void tell_switches(gfx::DrawSettings& told) {
    if (!g_program_choice.m_current)
        return;
    told.numbers.switches = static_cast<uint16_t>(g_program_choice.m_current->m_shader->m_switches);
    told.changed |= gfx::kProgramSwitches;
}

}  // namespace msr::game
