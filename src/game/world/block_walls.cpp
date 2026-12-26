// The walls around a group of blocks: lines around each part that hangs together, and around each hole in one. docs/blocks.md, "The walls".
#include <cmath>

#include "game/world/blocks.h"

namespace msr::game {
namespace {

constexpr float kSize = 100.0f, kClose = 0.1f;

// The sides of a block, and the ways along its walls.
enum Way : uint32_t { kLeft, kUp, kRight, kDown };
Way next(Way way) { return Way((way + 1) & 3); }
Way last(Way way) { return Way((way + 3) & 3); }

struct Step { uint32_t column, row; };
// Past an edge it is no cell of the group's, also below 0.
Step beside(uint32_t column, uint32_t row, Way way) {   // in 0x001EBE48
    switch (way) {
        case kLeft: return {column - 1, row};
        case kUp: return {column, row + 1};
        case kRight: return {column + 1, row};
        default: return {column, row - 1};
    }
}

Vector2 corner(const Vector2& at, Way way) {            // @ 0x001EBE00
    switch (way) {
        case kLeft: return at;
        case kUp: return {at.x, at.y + kSize};
        case kRight: return {at.x + kSize, at.y + kSize};
        default: return {at.x + kSize, at.y};
    }
}

Vector2 corner_of_hole(const Vector2& at, Way way) {    // @ 0x001EBDB4
    switch (way) {
        case kLeft: return {at.x, at.y + kSize};
        case kUp: return {at.x + kSize, at.y + kSize};
        case kRight: return {at.x + kSize, at.y};
        default: return at;
    }
}

// The corners until they come back to the first.
class Line {
 public:
    Line(float number, const Vector2& first) : m_first(first), m_now(first) { m_polygon.m18 = number, m_polygon.m_closed = true; }
    void add(const Vector2& at) { m_now = at, m_polygon.m_corners.append({at, 0}); }
    bool is_closed() const {
        return !m_polygon.m_corners.empty() && std::fabs(m_now.x - m_first.x) < kClose && std::fabs(m_now.y - m_first.y) < kClose;
    }
    void give(PolygonsShape& walls) const {             // 0x001E5358
        walls.m_polygons.append(m_polygon);
        walls.m_bounds_are_old = true;
    }

 private:
    Polygon m_polygon;
    Vector2 m_first, m_now;
};

}  // namespace

const Block* BlockGroup::at(uint32_t column, uint32_t row) const {
    if (column >= m_columns || row >= m_rows) return nullptr;
    const uint32_t index = m_grid[row * m_columns + column];
    return index < m_blocks.size() ? &m_blocks[index] : nullptr;
}

bool BlockGroup::is_solid(uint32_t column, uint32_t row) const {
    const Block* const block = at(column, row);
    return block && block->m_state != BlockState::kBroken;
}

Vector2 BlockGroup::place_of(Cell cell) const { return {m_origin.x + float(cell.column) * kSize, m_origin.y + float(cell.row) * kSize}; }

// All that hangs together with the cell. False for what isn't blocks and touches the edge: that is outside, not a hole.
bool BlockGroup::fill(std::vector<uint8_t>& seen, std::vector<uint8_t>& done, Cell cell, bool solid) const {
    const auto [column, row] = cell;
    seen[row * m_columns + column] = 1;
    if (is_solid(column, row) == solid) done[row * m_columns + column] = 1;
    bool whole = solid || (column != 0 && column != m_columns - 1 && row != 0 && row != m_rows - 1);
    for (const Way way : {kLeft, kRight, kDown, kUp}) {
        const Step to = beside(column, row, way);
        if (to.column >= m_columns || to.row >= m_rows) continue;
        const size_t index = to.row * m_columns + to.column;
        if (!seen[index] && !done[index] && is_solid(to.column, to.row) == solid && !fill(seen, done, {to.column, to.row}, solid)) whole = false;
    }
    return whole;
}

void BlockGroup::trace(Cell cell, PolygonsShape& walls) const {
    Way way = kLeft;
    Line line(0, corner(place_of(cell), way));
    do {
        const Step side = beside(cell.column, cell.row, next(way));
        if (!is_solid(side.column, side.row)) {
            way = next(way);
            line.add(corner(place_of(cell), way));
            continue;
        }
        cell = {side.column, side.row};
        const Step ahead = beside(cell.column, cell.row, way);
        if (!is_solid(ahead.column, ahead.row)) continue;
        line.add(corner(place_of(cell), way));
        way = last(way);
        cell = {ahead.column, ahead.row};
    } while (!line.is_closed());
    line.give(walls);
}

// The other way round, in what isn't blocks.
void BlockGroup::trace_hole(Cell cell, PolygonsShape& walls) const {
    Way way = kDown;
    Line line(m_origin.z, corner_of_hole(place_of(cell), way));
    do {
        const Step side = beside(cell.column, cell.row, last(way));
        if (is_solid(side.column, side.row)) {
            way = last(way);
            line.add(corner_of_hole(place_of(cell), way));
            continue;
        }
        cell = {side.column, side.row};
        const Step ahead = beside(cell.column, cell.row, way);
        if (is_solid(ahead.column, ahead.row)) continue;
        line.add(corner_of_hole(place_of(cell), way));
        way = next(way);
        cell = {ahead.column, ahead.row};
    } while (!line.is_closed());
    line.give(walls);
}

// FIX (A): the original has room for 100 cells here, and writes past it for a larger group. docs/fixes.md
void BlockGroup::find_walls() {
    auto& walls = static_cast<PolygonsShape&>(*m_collider.m_shape);
    walls.m_polygons.clear();
    walls.m_bounds_are_old = true;
    std::vector<uint8_t> done(m_grid.size());
    std::vector<Cell> parts, holes;
    for (uint32_t row = 0; row < m_rows; ++row)
        for (uint32_t column = 0; column < m_columns; ++column) {
            if (done[row * m_columns + column]) continue;
            std::vector<uint8_t> seen(m_grid.size());
            const bool solid = is_solid(column, row);
            if (fill(seen, done, {column, row}, solid)) (solid ? parts : holes).push_back({column, row});
        }
    for (const Cell& cell : parts) trace(cell, walls);
    for (const Cell& cell : holes) trace_hole(cell, walls);
    m_collider.m_bounds_are_old = true;   // 0x001ED028
    m_collider.tell_of_change();
}

}  // namespace msr::game
