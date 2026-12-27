// The edges of polygons, one after the other, and who is told of a contact with one. For the .cpp files of the tests for contact. docs/collision.md.
#pragma once
#include <utility>

#include "game/collision/contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"

namespace msr::game::plane {

struct Edge {
    Vector2 from, to;
};

inline uint32_t edges_of(const Polygon& polygon) {
    const uint32_t corners = polygon.m_corners.size();
    return !polygon.m_closed && corners != 0 ? corners - 1 : corners;
}
inline Edge edge_of(const Polygon& polygon, uint32_t corner) {   // 0x0020FC58
    const Polygon::Corner* const corners = polygon.m_corners.begin();
    return {corners[corner].at, corners[polygon.m_corners.size() - 1 == corner ? 0 : corner + 1].at};
}

// Each edge that box may reach, or just each one of polygons without a tree, until `see(its polygon's number, the corner it begins at)` is false.
template <class See> void visit_edges(const PolygonsShape& shape, const Bounds2& box, See&& see) {
    const auto& polygons = shape.m_polygons;
    if (!shape.m_has_nodes) {
        for (uint32_t i = 0; i < polygons.size(); ++i)
            for (uint32_t j = 0; j < edges_of(polygons.begin()[i]); ++j)
                if (!see(i, j)) return;
        return;
    }
    visit(shape.m_nodes, box, [&](uint32_t thing) {
        const uint32_t number = thing >> 16, corner = thing & 0xFFFF;
        // FIX (A): the original looks for an edge that isn't there outside the lists
        const bool is_there = number < polygons.size() && corner < polygons.begin()[number].m_corners.size() && edges_of(polygons.begin()[number]) != 0;
        return !is_there || see(number, corner);
    });
}

// Puts a contact with polygons where they are, and tells of it. vtable 0x006E7710
struct EdgeTeller {
    ShapeListener* const listener;                   // +0x18
    const Vector3 at;                                // +0x04
    const bool swaps = false;                        // +0x10, bit 0x2: whether a contact's two directions change places

    uint32_t tell(const Polygon& polygon, uint32_t edge, Contact contact) const {   // @ 0x00545740
        if (!listener) return kTouched;
        contact.m_at = {canonical(contact.m_at.x + at.x + 0.0f), canonical(contact.m_at.y + at.y + 0.0f), canonical(contact.m_at.z + at.z + polygon.m18 * 0.5f)};
        if (swaps) std::swap(contact.m_toward, contact.m_normal);
        contact.m_says |= Contact::kAt | Contact::kEdge;
        return listener->touched(edge, contact);
    }
};

}  // namespace msr::game::plane
