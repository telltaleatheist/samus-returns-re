// What is known of one map: the squares she has been in, and how they are kept.
#include <algorithm>
#include <cstdint>
#include <span>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/blackboard.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap.h"

namespace msr::game {

namespace {

const StringId kCells("CellsState"), kMarkers("MarkersState");

}  // namespace

int32_t MinimapScenario::count_free_pins() const {
    return int32_t(std::ranges::count_if(m_pin_kinds, [](uint8_t kind) { return kind < 0x80; }));
}

uint8_t MinimapScenario::pin_at(int32_t column, int32_t row) const {
    for (size_t i = 0; i < kPins; ++i)
        if (m_pin_columns[i] == column && m_pin_rows[i] == row) return m_pin_kinds[i];
    return 0;
}

bool MinimapScenario::has_pin_at(int32_t column, int32_t row) const {
    for (size_t i = 0; i < kPins; ++i)
        if (m_pin_columns[i] == column && m_pin_rows[i] == row) return true;
    return false;
}

bool MinimapScenario::can_hold_pin(int32_t column, int32_t row) {
    const MinimapCell* const its = cell(column, row);
    return its && its->m_square && its->m_state != 0 && its->m_state != 4 && its->m_state != 8 && !has_pin_at(column, row);
}

void MinimapScenario::add_pin(int32_t column, int32_t row, uint8_t kind) {
    if (const auto free = std::ranges::find_if(m_pin_kinds, [](uint8_t each) { return each < 0x80; }); free != m_pin_kinds.end()) {
        const auto at = size_t(free - m_pin_kinds.begin());
        m_pin_columns[at] = static_cast<uint8_t>(column), m_pin_rows[at] = static_cast<uint8_t>(row), m_pin_kinds[at] = kind;
    }
    m_pins_changed = true;
}

void MinimapScenario::remove_pin(int32_t column, int32_t row) {
    for (size_t i = 0; i < kPins; ++i)
        if (m_pin_columns[i] == column && m_pin_rows[i] == row) {
            m_pin_columns[i] = m_pin_rows[i] = m_pin_kinds[i] = 0;
            break;
        }
    m_pins_changed = true;
}

void MinimapScenario::remove_pins() {
    m_pin_columns = {}, m_pin_rows = {}, m_pin_kinds = {};
    m_pins_changed = true;
}

MinimapScenario::MinimapScenario(MinimapData&& data) : m_data(std::move(data)), m_cells(grid()) {
    for (MinimapSquare& each : m_data.m_squares) {
        const size_t at = static_cast<size_t>(each.m_row) * static_cast<size_t>(m_data.m_columns) + each.m_column;
        if (at >= m_cells.size()) m_cells.resize(at + 1);
        m_cells[at].m_square = &each;
    }
    find_pictures();
}

MinimapCell* MinimapScenario::cell(int32_t column, int32_t row) {
    if (column < 0 || column >= m_data.m_columns || row < 0 || row >= m_data.m_rows) return nullptr;
    return &m_cells[static_cast<size_t>(row) * static_cast<size_t>(m_data.m_columns) + static_cast<size_t>(column)];
}

MinimapSquare* MinimapScenario::square_at(int32_t column, int32_t row) {
    MinimapCell* const its = cell(column, row);
    return its ? its->m_square : nullptr;
}

void MinimapScenario::set_seen(MinimapCell& cell, bool seen) {
    if (!cell.m_square || cell.been_there() == seen) return;
    cell.m_state = static_cast<uint8_t>(seen ? cell.m_state + 1 : cell.m_state - 1);
    light(cell, -1, true);                           // which is over at the next step
    update(cell);
    m_cells_changed = true;
}

void MinimapScenario::visit_all() {
    for (int32_t column = 0; column < m_data.m_columns; ++column)
        for (int32_t row = 0; row < m_data.m_rows; ++row) set_seen(*cell(column, row), true);
    keep_as_known(m_data.m_name, m_data.m_levels[0]);
}

// One that isn't shown isn't kept for this alone, as in the original.
void MinimapScenario::visit_and_scan_all(bool is_shown) {
    for (int32_t column = 0; column < m_data.m_columns; ++column)
        for (int32_t row = 0; row < m_data.m_rows; ++row) {
            MinimapCell& each = *cell(column, row);
            each.m_state = each.m_square ? MinimapCell::kBeenThere | MinimapCell::kScanned : MinimapCell::kScanned;
            if (each.m_square && is_shown) update(each), m_cells_changed = true;
        }
    keep_as_known(m_data.m_name, m_data.m_levels[0]);
}

void MinimapScenario::keep(Blackboard& board) {
    const uint32_t section = m_data.m_name.hash();
    if (m_cells_changed) {
        std::vector<uint8_t> states;
        states.reserve(m_cells.size());
        for (const MinimapCell& each : m_cells) {
            const uint8_t state = each.m_state;
            states.push_back(state >= 8 ? static_cast<uint8_t>(state - 8) : state >= 4 ? static_cast<uint8_t>(MinimapCell::kScanned | (state & MinimapCell::kBeenThere)) : state);
        }
        board.set(section, kCells, states);
        m_cells_changed = false;
    }
    if (m_pins_changed) {
        std::array<uint8_t, 3 * kPins> pins;
        for (size_t i = 0; i < kPins; ++i) pins[3 * i] = m_pin_columns[i], pins[3 * i + 1] = m_pin_rows[i], pins[3 * i + 2] = m_pin_kinds[i];
        board.set(section, kMarkers, pins);
        m_pins_changed = false;
    }
}

void MinimapScenario::take_back(Blackboard& board) {
    const uint32_t section = m_data.m_name.hash();
    std::vector<uint8_t> kept;
    if (board.get(section, kCells, &kept) && kept.size() == m_cells.size()) {
        for (size_t i = 0; i < kept.size(); ++i) m_cells[i].m_state = kept[i], update(m_cells[i]);
    } else {
        for (MinimapCell& each : m_cells) each.m_state = 0;
        m_cells_changed = true;
        keep(board);
    }
    if (kept.clear(); board.get(section, kMarkers, &kept) && kept.size() == 3 * kPins) {
        for (size_t i = 0; i < kPins; ++i) m_pin_columns[i] = kept[3 * i], m_pin_rows[i] = kept[3 * i + 1], m_pin_kinds[i] = kept[3 * i + 2];
    } else {
        m_pin_columns = m_pin_rows = m_pin_kinds = {};
        m_pins_changed = true;
        keep(board);
    }
    m_cells_changed = m_pins_changed = false;
}

// --- what the Scan Pulse lights up ---

// FIX (A): squares outside the map are passed over. The original writes through null for them, and keeps clear of that only as the wave begins.
void MinimapScenario::send_wave(int32_t column, int32_t row) {
    constexpr float kPerSquare = 0x1.333334p-3f;     // 0.15, at 0x006C6A3C
    // How far each is, as the original has it written, and in its order: straight, across the corners, and the rest.
    constexpr struct { int32_t a, b; float far; } kRings[] = {
        {0, 0, 0},       {0, 1, 1},       {1, 1, 1.4142f}, {0, 2, 2},       {2, 2, 2.8284f}, {0, 3, 3},       {3, 3, 4.2426f}, {0, 4, 4},
        {4, 4, 5.6568f}, {1, 2, 2.236f},  {1, 3, 3.1622f}, {1, 4, 4.1231f}, {2, 3, 3.6055f}, {2, 4, 4.4721f}, {3, 4, 5}};
    const auto go = [&](int32_t across, int32_t up, float far) {
        MinimapCell* const its = cell(column + across, row + up);
        if (!its) return;
        its->m_state = static_cast<uint8_t>(its->m_state + 8);
        light(*its, crt::canonical(kPerSquare * far), its->m_state > 8);
    };
    for (const auto& ring : kRings) {
        const int32_t a = ring.a, b = ring.b;
        if (b == 0) {
            go(0, 0, ring.far);
        } else if (a == 0) {
            go(b, 0, ring.far), go(-b, 0, ring.far), go(0, b, ring.far), go(0, -b, ring.far);
        } else {
            const auto corners = [&](int32_t x, int32_t y) { go(x, y, ring.far), go(-x, -y, ring.far), go(-x, y, ring.far), go(x, -y, ring.far); };
            corners(a, b);
            if (a != b) corners(b, a);
        }
    }
}

void MinimapScenario::know_scanned(MinimapCell& cell) {
    cell.m_state = static_cast<uint8_t>(MinimapCell::kScanned | (cell.m_state & MinimapCell::kBeenThere));
    if (cell.m_square) update(cell);
    m_cells_changed = true;
}

// While a pool goes down a square is done a little sooner.
bool MinimapScenario::step_one(LitSquare& one, float seconds) {
    constexpr float kRate = 0x1.d1745ep+0f, kPoolRate = 2, kFades = 0x1.19999ap-1f;   // 1 / 0.55, 2, 0.55
    MinimapCell& cell = *one.m_cell;
    const uint8_t state = cell.m_state;
    if (state >= 8) {
        one.m_is_steady = state > 8;
        const float at = crt::canonical(1.0f - m_wave_clock);
        one.m_progress = one.m_is_steady || !(at > 0) ? 0.0f : std::min(at, 1.5f);
        return false;
    }
    if (state >= 4) {
        if (std::exchange(one.m_is_steady, state > 4) != one.m_is_steady) one.m_progress = 0;
        one.m_seconds = crt::canonical(one.m_seconds - seconds);
        if (one.m_seconds < 0) {
            const float left = crt::canonical(kFades + one.m_seconds);
            know_scanned(cell);
            light(cell, left, state > 4);            // it may move the list, and `one` with it
            return true;
        }
        if (!one.m_is_steady) one.m_progress = 1.5f;
        return false;
    }
    one.m_seconds = crt::canonical(one.m_seconds - seconds);
    if (one.m_seconds < 0) return true;
    one.m_progress = crt::canonical(1.0f - std::min(crt::canonical(one.m_seconds * (g_minimap && g_minimap->m_pool_step > 0 ? kPoolRate : kRate)), 1.0f));
    return false;
}

void MinimapScenario::go_on(size_t& at, float seconds) {
    if (!step_one(m_lit[at], seconds)) {
        ++at;
        return;
    }
    m_lit[at] = m_lit.back();
    m_lit.pop_back();
}

// One that is done makes way for another, which takes its step too.
void MinimapScenario::step_lit(float seconds) {
    if (m_wave_clock > -0.5f) m_wave_clock = std::max(crt::canonical(m_wave_clock - seconds), -0.5f);
    for (size_t at = 0; at < m_lit.size();) go_on(at, seconds);
}

void MinimapScenario::settle_lit() {
    for (size_t at = 0; at < m_lit.size(); ++at) step_one(m_lit[at], 0);
}

void MinimapScenario::take_wave_back() {
    constexpr float kLongEnough = 100;
    for (size_t at = 0; at < m_lit.size();) {
        MinimapCell& cell = *m_lit[at].m_cell;
        if (cell.m_state < 8) {
            ++at;
            continue;
        }
        cell.m_state = static_cast<uint8_t>(cell.m_state - 8);
        go_on(at, kLongEnough);
    }
}

void MinimapScenario::keep_wave() {
    m_cells_changed = true;
    for (const LitSquare& each : m_lit)
        if (each.m_cell->m_state >= 8) each.m_cell->m_state = static_cast<uint8_t>(each.m_cell->m_state - 4);
}

void MinimapScenario::end_lights() {
    for (const LitSquare& each : m_lit) {
        MinimapCell& cell = *each.m_cell;
        if (cell.m_state >= 8) cell.m_state = static_cast<uint8_t>(cell.m_state - 8);
        else if (cell.m_state >= 4) know_scanned(cell);
    }
    m_lit.clear();
}

}  // namespace msr::game
