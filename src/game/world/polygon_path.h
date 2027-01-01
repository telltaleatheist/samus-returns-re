// A creature's path along the outline of the level that it stands on, in place of the one along the walls of the NavMesh. docs/ways.md, "Along a polygon".
#pragma once
#include <cstdint>

#include "game/collision/shape.h"
#include "game/math/vector2.h"
#include "game/world/ground_path.h"

namespace msr::game {

class Space;

struct PolygonAsked {
    const Polygon* outline = nullptr;                // what it stands on
    uint32_t edge = 0;                               // the corner where the edge under it begins
    Vector2 stands_at;                               // where it touches that
    float half_side = 0;                             // how far it keeps from the edge of `within`
    float most_after = -1.0f;                        // how far it goes at most toward the next corners; below 0 for either: any length
    float most_before = -1.0f;                       // and the other way
    Space* within = nullptr;                         // its spawn point's, which it doesn't leave; null for any place
};

// Puts it into the path, which is empty. False without such an edge. @ 0x0025A344
bool follow_polygon(const PolygonAsked& asked, GroundPath& path);

}  // namespace msr::game
