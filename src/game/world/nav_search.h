// The search for a way around walls, through the polygons that a level's creatures can go through. docs/ways.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/math/vector2.h"

namespace msr::game {

class NavMesh;
struct LevelPath;

// A way from one place to another that keeps `radius` off the walls' corners: its places from first to last, those two among them, and one at each corner that it goes
// around. None if there is none, or if it was given up as too far; the two alone if where it begins is in no polygon. Who goes `through_blocks` goes through closed polygons.
// `narrow`: which of the places lie at a polygon that the file calls narrow; never the first nor the last.
// @ 0x002DC8B4, 0x006B8408, 0x006BF6F0
std::vector<Vector2> find_way(const NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through_blocks, std::vector<bool>* narrow = nullptr);

// The same as a path of one line, over the old one, which stays when there is no way.
bool find_way(const NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through_blocks, LevelPath& out);

}  // namespace msr::game
