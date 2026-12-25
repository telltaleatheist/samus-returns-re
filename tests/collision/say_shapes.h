// Writes out shapes and colliders for the probes, numbers as their bits.
#pragma once
#include <cstdio>
#include <cstring>
#include <string>

#include "game/collision/collider.h"

namespace said_shapes {

using namespace msr;
using namespace msr::game;

inline std::string said;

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
inline void say_place(const Matrix& m) {
    for (const auto& row : m.rows) say(row[0], row[1], row[2], row[3]);
}
inline void say_bounds(const Bounds2& b) { say(b.least.x, b.least.y, b.most.x, b.most.y); }

inline void say_shape(const Shape* shape) {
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
        said += "polygons", say_bounds(s->m_bounds), say(s->m_bounds_are_old, s->m_has_nodes, s->m_solid), said += "\n";
        for (const Polygon& p : s->m_polygons) {
            said += "polygon", say(p.m18, p.m_closed, p.m_bounds_are_old), say_bounds(p.m_bounds);
            for (const Polygon::Corner& c : p.m_corners) say(c.at.x, c.at.y, c.m_surface);
            said += "\n";
        }
        said += "nodes";
        for (const BoxNode& n : s->m_nodes) say_bounds(n.m_bounds), say(n.m_next);
        said += "\n";
    }
}

}  // namespace said_shapes
