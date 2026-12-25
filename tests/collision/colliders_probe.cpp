// Our reader of colliders on what tests/collision/colliders.py sends: the byte for +0x8C, and the file with its length. The answer is a length and a
// text that says what was read, numbers as their bits, or "damaged".
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/collision/collider.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string said;

template <class... Ts> void say(Ts... values) {
    char text[16];
    const auto one = [&](auto value) {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof value);
        std::snprintf(text, sizeof text, " %x", bits);
        said += text;
    };
    (one(values), ...);
}
void say_place(const Matrix& m) {
    for (const auto& row : m.rows) say(row[0], row[1], row[2], row[3]);
}
void say_bounds(const Bounds2& b) { say(b.least.x, b.least.y, b.most.x, b.most.y); }

void say_shape(const Shape* shape) {
    if (!shape) {
        said += "no shape\n";
        return;
    }
    said += "shape";
    say(static_cast<uint32_t>(shape->kind()));
    say_place(shape->m_place);
    if (const auto* s = dynamic_cast<const SegmentShape*>(shape)) say(s->m_from.x, s->m_from.y, s->m_to.x, s->m_to.y);
    if (const auto* s = dynamic_cast<const CircleShape*>(shape)) say(s->m_middle.x, s->m_middle.y, s->m_radius);
    if (const auto* s = dynamic_cast<const BoxShape*>(shape)) say(s->m_least.x, s->m_least.y, s->m_most.x, s->m_most.y);
    if (const auto* s = dynamic_cast<const CapsuleShape*>(shape)) say(s->m_middle.x, s->m_middle.y, s->m_half_length, s->m_radius);
    if (const auto* s = dynamic_cast<const TurnedBoxShape*>(shape))
        say(s->m_middle.x, s->m_middle.y, s->m_across.x, s->m_across.y, s->m_up.x, s->m_up.y, s->m_size.x, s->m_size.y, s->m_angle, s->m68);
    said += "\n";
    if (const auto* s = dynamic_cast<const PolygonsShape*>(shape)) {
        said += "polygons", say_bounds(s->m_bounds), say(s->m_bounds_are_old, s->m_has_nodes, s->m8C), said += "\n";
        for (const Polygon& p : s->m_polygons) {
            said += "polygon", say(p.m18, p.m_closed, p.m_bounds_are_old), say_bounds(p.m_bounds);
            for (const Polygon::Corner& c : p.m_corners) say(c.at.x, c.at.y, c.m08);
            said += "\n";
        }
        said += "nodes";
        for (const PolygonsNode& n : s->m_nodes) say_bounds(n.m_bounds), say(n.m10);
        said += "\n";
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    std::vector<ColliderRow> rows;
    uint32_t head[2];
    while (std::fread(head, 4, 2, stdin) == 2) {
        std::vector<uint8_t> file(head[1]);   // exactly as long, so that a sanitizer sees a read past the end
        if (std::fread(file.data(), 1, file.size(), stdin) != file.size()) return 1;
        said.clear();
        if (read_colliders(file, head[0] != 0, rows)) {
            for (const ColliderRow& row : rows) {
                const Collider& c = *row.m_collider;
                said += std::string("row ") + row.m_name.c_str() + "|" + row.m_kind.c_str() + "|" + row.m08.c_str() + "|" + c.m_name.c_str();
                say(row.m_layers), say_place(c.m_place), say_bounds(c.m_bounds), say(c.m_layers, c.m8A, c.m8C, c.m8D, c.m8E);
                said += "\n";
                say_shape(c.m_shape.get());
            }
        } else {
            said = rows.empty() ? "damaged\n" : "damaged, but not emptied\n";
        }
        const uint32_t size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
}
