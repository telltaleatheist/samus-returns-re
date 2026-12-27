#include "game/world/electric_area.h"

#include "game/collision/plane.h"

namespace msr::game {

void find_electric_area(const GroundPath& path, float half_side, ElectricArea& area) {
    using plane::minus, plane::over_length, plane::plus, plane::times;
    constexpr float kHigh = 65.0f;                   // from 0x005A3414
    Polygon& outline = area.m_outline;
    outline.m_corners.clear();
    outline.m18 = 0, outline.m_closed = outline.m_bounds_are_old = true;
    area.m_surface = 0;
    const uint32_t lines = path.lines();
    if (lines == 0) return;
    const auto normal = [&path](uint32_t number) {
        const GroundPath::Line line = path.line(number);
        return plane::left_of(minus(line.to, line.from));
    };
    const auto between = [&normal](uint32_t one, uint32_t other) { return times(plus(normal(one), normal(other)), 0.5f); };
    const auto longer = [half_side](const Vector2& end, const Vector2& other) { return plus(end, times(over_length(minus(end, other)), half_side)); };
    const auto add = [&outline](const Vector2& at) { outline.m_corners.append({at, 0}); };

    const GroundPath::Line first = path.line(0), last = path.line(lines - 1);
    const Vector2 begins = path.m_closed ? first.from : longer(first.from, first.to), ends = path.m_closed ? last.to : longer(last.to, last.from);
    add(begins);
    for (uint32_t i = 1; i < lines; ++i) add(path.line(i).from);
    add(ends);
    area.m_surface = outline.m_corners.size();
    add(plus(ends, times(path.m_closed ? between(0, lines - 1) : normal(lines - 1), kHigh)));
    for (uint32_t i = lines - 1; i > 0; --i) add(plus(path.line(i).from, times(between(i, i - 1), kHigh)));
    add(plus(begins, times(path.m_closed ? between(0, lines - 1) : normal(0), kHigh)));
}

}  // namespace msr::game
