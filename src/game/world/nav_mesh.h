// Where a level's creatures can go: its air, cut into polygons that lie side by side. docs/ways.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/collision/boxes.h"
#include "game/data/file_reader.h"
#include "game/math/vector2.h"

namespace msr::game {

class Blocks;
class NavMesh;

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

    void set_open(bool open);                        // those who go by its mesh hear of a change. In 0x001E51BC

    uint16_t m_number = 0;                           // +0x00, of the level's
    bool m_of_block = false;                         // +0x02, there the group and the number of the block that fills it; the block knows it (Block::m_fills)
    List<uint16_t> m_corners{10};                    // +0x04
    List<NavEdge> m_edges{10};                       // +0x1C
    NavMesh* m_mesh = nullptr;                       // +0x34, that it is of
    bool m_open = true;                              // +0x38, closed while its block isn't broken
    bool m_is_narrow = false;                        // +0x39, the file's: mostly of narrow passages. Who goes along a way may keep to its line there
};

struct NavCorners { uint16_t from, to; };

// A polygon and one of its edges.
struct NavPlace {
    uint16_t polygon = NavEdge::kNoPolygon;
    uint8_t edge = NavEdge::kNoEdge;
    bool operator==(const NavPlace&) const = default;
};

// The corners that lie in one of the level's shapes, by its name: who is bound to that shape doesn't walk past others.
struct NavRoute {
    static constexpr uint32_t k3dsSize = 0x114;
    StringId m_name;                                 // +0x00
    List<uint16_t> m_corners{};                      // +0x04, there room for 128
};

// Floors where creatures can land, by the name of the group that they are of.
struct NavFloors {
    static constexpr uint32_t k3dsSize = 0x28;
    struct Floor {
        static constexpr uint32_t k3dsSize = 0x1C;
        Vector2 m_from{0, 0};                        // +0x00
        Vector2 m_to{0, 0};                          // +0x08
        // +0x10 not kept, 12 bytes: four numbers that nothing ported reads
    };
    StringId m_name;                                 // +0x00
    List<Floor> m_floors{};                          // +0x04
};

// Who hears that a polygon closed or opened.
class NavListener {
 public:
    static constexpr uint32_t k3dsSize = 8;          // there whom to tell, and by which function
    virtual ~NavListener() = default;
    virtual void polygon_changed(uint16_t number) = 0;
};

class NavMesh {
 public:
    static constexpr uint16_t kNowhere = 0xFFFF;

    // A .bmsnav, and which of the blocks fill a polygon. False for a damaged one. @ 0x0016EE2C
    bool read(data::Bytes bytes, Blocks* blocks);
    // The one with that point, or kNowhere; a closed one counts only for who goes `through_blocks`. @ 0x001BD584
    uint16_t polygon_at(const Vector2& point, bool through_blocks) const;

    const NavPolygon& polygon(uint32_t number) const { return m_polygons.begin()[number]; }                       // @ 0x00541CCC
    const NavEdge& edge(uint32_t of, uint32_t number) const;                                              // one of nothing for a number beyond. @ 0x005CE3F4
    NavCorners corners(uint32_t of, uint32_t edge) const;                                                 // @ 0x001ECBF4
    const Vector2& at(uint16_t corner) const { return m_corners.begin()[corner]; }
    // Whether something is beyond that edge, and open or `through_blocks`. @ 0x005CE3A4
    bool leads_on(const NavEdge& edge, bool through_blocks) const { return edge.leads_on() && (through_blocks || polygon(edge.m_beyond).m_open); }

    // The wall that comes after one, going round with the air to the left; and the one before. A polygon that is closed ends behind a wall.
    NavPlace wall_after(NavPlace wall) const;                                                             // @ 0x005DB818
    NavPlace wall_before(NavPlace wall) const;                                                            // @ 0x005DB92C
    const NavRoute* route(const StringId& name) const;                                                    // null without one. In 0x005A0AD4
    const NavFloors* floors(const StringId& name) const;                                                  // the same. In 0x00314EC8

    void listen(NavListener& who);                   // from now on, after all others. @ 0x005414F4, 0x005415B0
    void stop_listening(const NavListener& who);     // @ 0x0054166C, 0x00541724
    void tell(uint16_t number) const;                // @ 0x001E51F4

    List<NavPolygon> m_polygons;                     // +0x08
    List<Vector2> m_corners;                         // +0x20
    // +0x38 not kept, 4 bytes: the z of a way's places, which are at 0 here: what it is wasn't found
    std::vector<NavListener*> m_told;                // +0x3C and +0x7C, there one list for a polygon that closes and one for one that opens; whoever is in one is in both
    List<NavRoute> m_routes;                         // +0xC0, there a table by name, 44 bytes
    List<NavFloors> m_floors;                        // +0xEC, there a table by name, 48 bytes
    List<BoxNode> m_boxes;                           // +0x11C, a tree of the polygons' boxes; empty: all are looked at

 private:
    bool holds(uint32_t number, const Vector2& point) const;                                             // @ 0x001D93DC
    bool read_polygon(data::FileReader& file, NavPolygon& polygon) const;                                 // @ 0x00191CBC
};

extern NavMesh* g_nav_mesh;                          // the level's, null without one. In the original's searcher at *0x0076F238

}  // namespace msr::game
