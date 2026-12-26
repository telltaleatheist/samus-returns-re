// Where a level's creatures can go: its air, cut into polygons that lie side by side. docs/ways.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/collision/boxes.h"
#include "game/data/file_reader.h"
#include "game/math/vector2.h"

namespace msr::game {

class Blocks;

// One edge of a polygon, from the corner of its number to the next, and what is beyond it.
struct NavEdge {
    static constexpr uint32_t k3dsSize = 0x14;
    static constexpr uint8_t kNoEdge = 0xFF;
    static constexpr uint16_t kNoPolygon = 0xFFFF;

    uint8_t m_number = kNoEdge;                      // +0x00
    uint16_t m_beyond = kNoPolygon;                  // +0x02, the polygon there, or none: a wall
    uint8_t m_its_edge = kNoEdge;                    // +0x04, and which of its edges this is
    float m_length = 0;                              // +0x08
    Vector2 m_along{0, 0};                           // +0x0C, of length 1

    bool leads_on() const { return m_number != kNoEdge && m_beyond != kNoPolygon && m_its_edge != kNoEdge; }
};

struct NavPolygon {                                  // @ 0x00192360
    static constexpr uint32_t k3dsSize = 0x3C;

    // +0x00 not kept, 2 bytes: which of the level's it is
    // +0x02 not kept, 2 bytes: the group and the number of the block that fills it; the block knows it (Block::m_fills)
    List<uint16_t> m_corners{10};                    // +0x04
    List<NavEdge> m_edges{10};                       // +0x1C
    // +0x34 not kept, 4 bytes: the mesh it is of
    // While its block isn't broken it is closed. Left out: that those who go by it hear of a change (0x00191BBC, 0x002BB3F8).
    bool m_open = true;                              // +0x38
    bool m39 = false;                                // +0x39, the file's; what goes along a way is told of it, and nothing ported asks
};

struct NavCorners { uint16_t from, to; };

class NavMesh {
 public:
    static constexpr uint16_t kNowhere = 0xFFFF;

    // A .bmsnav, and which of the blocks fill a polygon. False for a damaged one. @ 0x0016EE2C
    // Left out: which polygons a spawn point has, and where its creatures can land, two lists by name at the file's end; nothing ported asks for them.
    bool read(data::Bytes bytes, Blocks* blocks);
    // The one with that point, or kNowhere; a closed one counts only for who goes `through_blocks`. @ 0x001BD584
    uint16_t polygon_at(const Vector2& point, bool through_blocks) const;

    const NavPolygon& polygon(uint32_t number) const { return m_polygons.begin()[number]; }                       // @ 0x00541CCC
    const NavEdge& edge(uint32_t of, uint32_t number) const;                                              // one of nothing for a number beyond. @ 0x005CE3F4
    NavCorners corners(uint32_t of, uint32_t edge) const;                                                 // @ 0x001ECBF4
    const Vector2& at(uint16_t corner) const { return m_corners.begin()[corner]; }
    // Whether something is beyond that edge, and open or `through_blocks`. @ 0x005CE3A4
    bool leads_on(const NavEdge& edge, bool through_blocks) const { return edge.leads_on() && (through_blocks || polygon(edge.m_beyond).m_open); }

    List<NavPolygon> m_polygons;                     // +0x08
    List<Vector2> m_corners;                         // +0x20
    // +0x38 not kept, 4 bytes: a z for all, which only places have that nothing asks for it
    // +0x3C not kept, 224 bytes: who hears that a polygon closed or opened, and the lists that are left out
    List<BoxNode> m_boxes;                           // +0x11C, a tree of the polygons' boxes; empty: all are looked at

 private:
    bool holds(uint32_t number, const Vector2& point) const;                                             // @ 0x001D93DC
    bool read_polygon(data::FileReader& file, NavPolygon& polygon) const;                                 // @ 0x00191CBC
};

extern NavMesh* g_nav_mesh;                          // the level's, null without one. In the original's searcher at *0x0076F238

}  // namespace msr::game
