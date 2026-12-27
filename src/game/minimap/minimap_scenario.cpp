// What is known of one map: the squares she has been in, and how they are kept.
#include <algorithm>
#include <span>

#include "game/engine/blackboard.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap.h"

namespace msr::game {

namespace {

const StringId kCells("CellsState"), kMarkers("MarkersState");

}  // namespace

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

// Left out: that it lights up (0x0020FAA0).
void MinimapScenario::set_seen(MinimapCell& cell, bool seen) {
    if (!cell.m_square || cell.been_there() == seen) return;
    cell.m_state = static_cast<uint8_t>(seen ? cell.m_state + 1 : cell.m_state - 1);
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

}  // namespace msr::game
