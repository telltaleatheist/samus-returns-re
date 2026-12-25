// A level's sub-areas (.bmssa): which groups of things, lights and packs belong to each part of the map. docs/sub-areas.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/data/pack_files.h"

namespace msr::game {

class Blackboard;

// One way a sub-area can be. What it leaves empty, the one called "Default" gives. The parts are turned on by number in 0x00147FAC.
struct SubAreaSetup {
    static constexpr uint32_t k3dsSize = 0x80;

    StringId m_name;                             // +0x00
    StringId m_look;                             // +0x04, the surroundings' preset
    StringId m_sound;                            // +0x08, the surroundings' sounds
    // +0x0C not kept, 4 bytes: a name that the file doesn't give and nothing else was seen to set
    StringId m_scenery;                          // +0x10, part 5: a group of scenery
    StringId m_area_lights;                      // +0x14, part 1: a group of lights, "lg_<sub-area>"
    StringId m_lights;                           // +0x18, part 2: "lg_<sub-area>_<setup>"
    StringId m_area_actors;                      // +0x1C, part 3: a group of actors, "ssg_<sub-area>"
    StringId m_setup_actors;                     // +0x20, part 4: "ssg_<sub-area>_<setup>"
    StringId m_actors;                           // +0x24, part 6: a group of actors
    StringId m_blocks;                           // +0x28, part 7: a group of blocks that break
    StringId m_walls;                            // +0x2C, part 0: the shape from .bmscd
    StringId m_pack;                             // +0x30, "subarea_<scenario>_<sub-area>_<setup>"
    List<StringId> m_actor_files;                // +0x34
    List<StringId> m_cameras;                    // +0x4C, the shapes from .bmscc
    List<StringId> m_cutscenes;                  // +0x64
    bool m_cameras_wait = false;                 // +0x7C, its cameras aren't used from the level's start
};

struct SubArea {
    static constexpr uint32_t k3dsSize = 0x40;

    void set_name(const StringId& name, const StringId& scenario);   // @ 0x0015DDE0, with the two names that 0x001465BC sets after it
    SubAreaSetup* find(const StringId& setup);   // @ 0x00181EB4, null when there is none

    StringId m_name;                             // +0x00
    List<SubAreaSetup> m_setups{0, 2};           // +0x04
    // Used for a part that the setup has no name for.
    StringId m_actors;                           // +0x1C, "eg_SubArea_<name>"
    StringId m_blocks;                           // +0x20, "bg_SubArea_<name>"
    StringId m_scenery;                          // +0x24, "sg_SubArea_<name>"
    StringId m_area_lights;                      // +0x28, "lg_<name>"
    // +0x2C not kept, 4 bytes: the same for part 2, which nothing here sets
    StringId m_area_actors;                      // +0x30, "ssg_<name>"
    // +0x34 not kept, 4 bytes: the same for part 4, which nothing here sets
    StringId m_pack;                             // +0x38, "subarea_<scenario>_<name>_default"
    StringId m_setup_key;                        // +0x3C, "<name>_CurrentSetupId": what the blackboard keeps its setup under
};

// How a sub-area is now.
struct SubAreaState {
    static constexpr uint32_t k3dsSize = 0x2C;

    // The setup it has; if there is none of that name, the default one; if there is none of those, null.
    const SubAreaSetup* setup() const;           // @ 0x0019DBEC

    SubArea* m_area = nullptr;                   // +0x00
    StringId m_setup;                            // +0x04
    // +0x08 not kept, 36 bytes: what is on of its eight parts, 0x00147FAC
};

// The level's music by setup and sub-area (.bmsem, 0x00164B60): only the names, the music itself isn't read yet.
struct MusicOfArea {
    static constexpr uint32_t k3dsSize = 0x40;
    StringId m_area;                             // +0x00
    // +0x04 not kept, 60 bytes: the music, 0x00164B60
};
struct MusicOfSetup {
    static constexpr uint32_t k3dsSize = 0x1C;
    StringId m_setup;                            // +0x00
    List<MusicOfArea> m_areas;                   // +0x04
};
struct MusicOfKind {
    static constexpr uint32_t k3dsSize = 0x1C;
    StringId m_kind;                             // +0x00
    List<MusicOfSetup> m_setups;                 // +0x04
};

class SubAreas {
 public:
    static constexpr uint32_t k3dsSize = 0x1C8;

    // @ 0x001465BC, less opening the file, and less turning off and dropping what the last level had on (0x001619AC). False, and no sub-areas, for a
    // file that ends too early. `music` may be null.
    bool read(data::Bytes file, const StringId& scenario, const List<MusicOfKind>* music);
    // Each sub-area has the setup that the blackboard's section has for it, or the default one. Then the cameras' shapes are put to use.
    void start(Blackboard& board, uint32_t section);              // @ 0x00146058

    SubAreaState* begin() { return m_states.begin(); }
    SubAreaState* end() { return m_states.end(); }
    List<SubArea>& areas() { return m_areas; }

 private:
    // A setup that only the music knows becomes a copy of the default one, with its name.
    void add_setups_of(const List<MusicOfKind>& music);           // @ 0x0015F054

    // +0x000 not kept, 320 bytes: the sub-area being entered or left, its packs and actor files, 0x00145920, 0x0015FEA4
    List<SubAreaState> m_states;                 // +0x140
    List<SubArea> m_areas;                       // +0x158
    // +0x170 not kept, 88 bytes: more of the first
};
extern SubAreas* g_sub_areas;                    // @ 0x0076F240

// In the level's shapes (level_shapes.h). Nothing without a level.
void use_camera_shape(const StringId& name);     // 0x00179BBC, unless it is in use already
void settle_camera_shapes();                     // 0x001D2248

}  // namespace msr::game
