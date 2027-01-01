#include "upgrades/hud/signs.h"

#include <cmath>
#include <cstddef>
#include <utility>

namespace msr::hud {

namespace {

Line placed(Line line, Point at, float size, float turned = 0) {
    const float c = std::cos(turned), s = std::sin(turned);
    for (Point& p : line) p = {at.x + (p.x * c - p.y * s) * size, at.y + (p.x * s + p.y * c) * size};
    return line;
}

}  // namespace

void rocket(Canvas& canvas, Point at, float size, const Tint& color) {
    Line line{{0, -20}};
    curve(line, {9, -12}, {9, 0});
    for (const Point p : {Point{9, 10}, {16, 20}, {-16, 20}, {-9, 10}, {-9, 0}}) line.push_back(p);
    curve(line, {-9, -12}, {0, -20});
    canvas.fill(placed(std::move(line), at, size, 0.785398f), color);
}

void bomb(Canvas& canvas, Point at, float size, const Tint& color) {
    canvas.ring(at, 14 * size, 5 * size, color);
    canvas.disc(at, 6.5f * size, color);
}

void helix(Canvas& canvas, Point at, float size, const Tint& color) {
    for (const float side : {1.0f, -1.0f}) {
        Line line{{-9 * side, -18}};
        curve(line, {-9 * side, -6}, {0, 0});
        curve(line, {9 * side, 6}, {9 * side, 18});
        canvas.stroke(placed(std::move(line), at, size), 4 * size, color);
    }
    for (const float y : {-12.0f, 12.0f}) canvas.stroke(placed({{-7, y}, {7, y}}, at, size), 4 * size, color);
}

void metroid(Canvas& canvas, Point at, float size, const Tint& color) {
    Line line = arc_over({-18, 4}, {18, 4}, 18, 20);
    curve(line, {14, 9}, {9, 7});
    for (const Point p : {Point{11, 18}, {4, 9}, {0, 18}, {-4, 9}, {-11, 18}, {-9, 7}}) line.push_back(p);
    curve(line, {-14, 9}, {-18, 4});
    canvas.fill(placed(std::move(line), at, size), color);
}

void ability(Canvas& canvas, size_t which, Point at, float size, const Tint& color) {
    const auto line = [&](Line points, bool closed = false) { canvas.stroke(placed(std::move(points), at, size), 4 * size, color, closed, true); };
    switch (which) {
        case 0:   // waves
            line(arc_over({-12, 10}, {12, 10}, 17)), line(arc_over({-5, 14}, {5, 14}, 7)), line(arc_over({-18, 4}, {18, 4}, 26));
            break;
        case 1:   // lightning
            line({{3, -17}, {-9, 3}, {0, 3}, {-3, 17}, {10, -4}, {1, -4}}, true);
            break;
        case 2:   // shots, one behind the other
            line({{-16, -8}, {8, -8}}), line({{-16, 0}, {16, 0}}), line({{-16, 8}, {8, 8}});
            break;
        default:  // time
            canvas.ring(at, 15 * size, 4 * size, color);
            line({{0, -9}, {0, 0}, {7, 5}});
    }
}

}  // namespace msr::hud
