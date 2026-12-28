// The path along the ground that a walking creature keeps to: from where it stands along the walls of the level's polygons, both ways. docs/ways.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/world/nav_mesh.h"

namespace msr::game {

struct GroundPath {
    enum class Of : int32_t { kWall = 1, kBlock = 2 };   // that line of it is part of the level, or a block's side

    struct Point {
        static constexpr uint32_t k3dsSize = 0x0C;
        Vector2 at{0, 0};                            // +0x00
        Of of = Of::kWall;                           // +0x08, the line that begins there
    };

    struct Line { Vector2 from{0, 0}, to{0, 0}; };

    uint32_t lines() const { return m_points.size() - (m_closed || m_points.empty() ? 0 : 1); }
    Line line(uint32_t number) const;                // @ 0x006BE208
    float length(uint32_t number) const { return number < lines() ? m_lengths.begin()[number] : -1.0f; }   // @ 0x005B9458
    // How high it is there, or at the nearer end for a place beside it. False for none. In 0x004375F4
    bool height_at(float x, float& height) const;
    // The line after one, or the one before, all round, also where the path isn't closed.
    uint32_t next(uint32_t number, bool onward) const;
    float distance(uint32_t number, const Vector2& from, Vector2* at = nullptr) const;   // of a place from that line, and where on it. @ 0x005CDBE8
    // The line nearest to a place, how far along it that is, 0 to 1, and the place there. -1 without a line, or for a NaN.
    // `other`: a later line that is as near, if there is one, or -1. @ 0x006BE890
    struct OnLine { int32_t line = -1; float share = 0; };
    int32_t nearest(const Vector2& to, float* share, Vector2* at, OnLine* other = nullptr) const;
    // Along it from one place on it to another, that way round; the greatest number where it ends before. @ 0x005A2BE8
    float along(const OnLine& from, const Vector2& from_at, const OnLine& to, const Vector2& to_at, bool onward) const;

    void clear();                                    // @ 0x0038D43C
    void add(const Vector2& at, Of of);              // @ 0x0038D4C4
    void close();                                    // its end is its beginning. @ 0x0038D180

    List<Point> m_points;                            // +0x00
    // +0x18 not kept, 4 bytes: a number, 0 at first; nothing ported asks
    bool m_closed = false;                           // +0x1C
    // +0x1D not kept, 1 byte: something was added
    List<float> m_lengths;                           // +0x30, of each line
    List<uint16_t> m_polygons;                       // +0x48, that it goes by, some more than once; there room for 128
};

// Why a path goes no farther to one side.
enum class PathEnd : uint8_t { kLength = 0, kSteep = 1, kRoute = 2, kRouteAtOnce = 3, kAllRound = 4, kNone = 5 };

struct GroundAsked {
    Vector2 stands_at;                               // where it touches the ground
    Vector2 middle;                                  // its own place
    Vector2 up;                                      // away from the ground there; counts only if the two are the same
    float radius = 0;                                // it stays so far from the path's ends, where those are steep or its route's
    float least_up = 0;                              // how much the ground must look up, 1 for level ground
    float most_after = -1.0f;                        // how far it goes at most, the way that wall_after does, right on ground; below 0: any length
    float most_before = -1.0f;                       // and the other way
    const NavRoute* route = nullptr;                 // whose corners it doesn't leave; null for any
};

// Puts it into the path, which is empty. False if there is no wall where it stands, and then ends are kNone. @ 0x005A0AD4
bool find_ground_path(const NavMesh& mesh, const GroundAsked& asked, GroundPath& path, PathEnd& after, PathEnd& before);

}  // namespace msr::game
