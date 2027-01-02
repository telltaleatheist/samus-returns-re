// The search for a way around walls, through the polygons that a level's creatures can go through. docs/ways.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/math/vector2.h"
#include "game/world/nav_mesh.h"
#include "game/world/scenario.h"

namespace msr::game {

// A way from one place to another that keeps `radius` off the walls' corners: its places from first to last, those two among them, and one at each corner that it goes
// around. None if there is none, or if it was given up as too far; the two alone if where it begins is in no polygon. Who goes `through_blocks` goes through closed polygons.
// `narrow`: which of the places lie at a polygon that the file calls narrow; never the first nor the last.
// @ 0x002DC8B4, 0x006B8408, 0x006BF6F0
std::vector<Vector2> find_way(const NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through_blocks, std::vector<bool>* narrow = nullptr);

// A way that is kept, as a path of one line. It is no longer good once a polygon closes that it goes through, as when a block comes back: who follows it then stands still (ai_path_following.h).
// vtable 0x006E7400
struct FoundWay : LevelPath,                         // +0x00
                  NavListener {                      // +0xF44
    static constexpr uint32_t k3dsSize = 0xF50;

    FoundWay() = default;                            // @ 0x006B82B4
    FoundWay(const FoundWay&) = delete;
    FoundWay& operator=(const FoundWay&) = delete;
    ~FoundWay() override { listen_to(nullptr); }     // @ 0x006B8334
    void listen_to(NavMesh* mesh);                   // and no longer to another. @ 0x006B7FA8
    void polygon_changed(uint16_t number) override;  // there told only of those that close. @ 0x006B81B4

    std::vector<uint16_t> polygons;                  // +0xE40, all but the last one, where it ends; none if it goes straight

 private:
    NavMesh* m_mesh = nullptr;                       // +0xF4C
};

// The same as such a way, over the old one, which stays when there is none.
bool find_way(NavMesh& mesh, float radius, const Vector2& from, const Vector2& to, bool through_blocks, FoundWay& out);

}  // namespace msr::game
