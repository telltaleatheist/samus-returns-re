// A level's walls and its camera's shapes: those its files have, the spaces they stand in, and which are in use. docs/collision.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/collision/collider.h"
#include "game/collision/space.h"

namespace msr::game {

class Blackboard;

// The scenario's part of them; the rest of it isn't ported.
class LevelShapes {
 public:
    LevelShapes();                                   // @ 0x00178E5C, 0x00158614: the two spaces

    // Reads a .bmscd, or a .bmscc: each once, before any is in use. False, and none of them, for a damaged file.
    bool read_walls(data::Bytes bytes);              // @ 0x001573BC, less use_kept_walls
    bool read_cameras(data::Bytes bytes) { return read_colliders(bytes, true, m_cameras); }   // @ 0x00157C80

    // The walls of that name take the place of those in use. With a blackboard, its section keeps the name. Nothing for a name that isn't there.
    void use_walls(const StringId& name, Blackboard* board = nullptr, uint32_t section = 0);   // @ 0x00178FCC
    void use_kept_walls(Blackboard& board, uint32_t section);   // @ 0x00179D28: those whose name was kept, or "collision"
    void use_camera(const StringId& name);           // @ 0x00179BBC, unless it is in use already
    void stop_camera(const StringId& name);          // @ 0x0059DD90, no longer, if it is
    Collider* camera(const StringId& name);          // in use or not; null when there is none. @ 0x005E37AC

    Space m_space;                                   // +0x4D8, all that can be bumped into
    Space m_camera_space;                            // +0x4DC
    std::vector<ColliderRow> m_walls;                // +0x4E0
    Collider* m_walls_in_use = nullptr;              // +0x4F8
    std::vector<ColliderRow> m_cameras;              // +0x4FC
};
extern LevelShapes* g_level_shapes;                  // null without a level

}  // namespace msr::game
