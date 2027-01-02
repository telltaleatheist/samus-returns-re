// The level that is loaded: which, what its list puts in it, and what of that is turned on. docs/scenario.md.
#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/collision/boxes.h"
#include "game/collision/shape.h"
#include "game/data/pack_files.h"
#include "game/math/vector3.h"
#include "game/reflection/class.h"
#include "game/world/arenas.h"
#include "game/world/scenario_entities.h"

namespace msr::data {
class FileReader;
}

namespace msr::game {

class ActorClasses;

// What a level's list names besides its actors, for scripts and components to ask for.
struct LevelPoint {
    StringId name;                       // +0x00, a text of its own in the original, as in the next two
    Vector3 at{0, 0, 0};                 // +0x14
    Vector3 angles{0, 0, 0};             // +0x20, in radians, each within half a turn
};
struct LevelPath {                       // vtable 0x006CBC00, @ 0x0017F8D0
    StringId name;                       // +0x04
    std::vector<std::vector<Vector3>> lines;   // +0x18
    std::vector<bool> narrow;            // of a way that was found: which of its places are at a narrow polygon (nav_mesh.h). There each place's +0x14
    bool is_good = true;                 // ours alone: of a way that was found (nav_search.h), +0x04 there: none of its polygons has closed since. A path of a level always is (0x0059FD78)

    Bounds3 bounds(size_t line) const;   // around all its places. @ 0x005A8D40, 0x005A8C24

    // Between two places of a line.
    struct Nearest {
        int32_t line = -1, node = -1;    // the first of the two; -1: no line has two places
        float share = 0;                 // of the way from it to the next
        float square = 0;                // of how far off that is
    };
    Nearest nearest(const Vector3& to) const;   // of all lines. @ 0x0059FB9C
};
struct LevelShape {
    StringId name;                       // +0x00
    std::unique_ptr<Shape> shape;        // +0x04
};
// A way to look at a level, by one of the camera's controllers. vtable 0x006CC648
struct CLogicCamera : CTypedObject {      // @ 0x00180AA8, 0x00180A34
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;               // @ 0x00799590
    static void declare(Declare<CLogicCamera>&) {}   // @ 0x002733D8
    const CClass* get_class() const override { return &s_class; }

    StringId name;                       // +0x08
    StringId controller;                 // +0x1C
    bool is_static = false;              // +0x30
    Vector3 position{0, 0, 0};           // +0x34
    Vector3 direction{0, 0, 0};          // +0x40
    float fov_x = 45.0f;                 // +0x4C
    float min_extra_z_distance = 0;      // +0x50
    float max_extra_z_distance = 0;      // +0x54
    float default_interpolation = -1.0f; // +0x58
};
// The last one that came is the first.
template <class T> using ByName = std::deque<T>;
template <class T> const T* find(const ByName<T>& all, const StringId& name) {
    const auto found = std::ranges::find(all, name, &T::name);
    return found == all.end() ? nullptr : &*found;
}

// Only what ported code needs of the original's CScenario, 0x54C bytes. Its walls and its camera's shapes: level_shapes.h.
class Scenario : public ScenarioEntities {
 public:
    Scenario(EntityLists& of_game, const StringId& level, const StringId& name) : ScenarioEntities(of_game), m_level(level), m_name(name) {}   // @ 0x00158614
    // Everything is taken out of it, and its actors are deleted when the lists are settled, which outlive it. @ 0x0059E5BC, 0x00158234, 0x00158518
    ~Scenario();
    void empty();                                                         // all that is in it leaves, and its actors go. In 0x001329FC

    // Reads the level's list (.bmsld) and makes its actors. FIX (A): false for a damaged file, of which what comes before the damage stays.
    // @ 0x001668C8, but for what docs/scenario.md says
    bool read_list(data::Bytes file, ActorClasses& classes);

    StringId m_level;                    // +0x008
    StringId m_name;                     // +0x00C
    ByName<LevelPath> m_paths;           // +0x028
    Arenas m_arenas;                     // +0x054
    std::vector<Handle<CSpawnGroupComponent>> m_metroid_groups;   // +0x288, a chain there: each that Metroids come from, in the order they came. @ 0x002A3CC4, 0x0059DCD0
    ByName<CLogicCamera> m_cameras;       // +0x090
    ByName<LevelPoint> m_points;         // +0x0BC
    ByName<LevelShape> m_shapes;         // +0x2E8
    float m318[4]{};                     // +0x318, of the list; what for: not known
    std::vector<StringId> m_sounds;      // +0x328, the sounds that its .bmsnd names, to have at hand
    List<CCharClass*> m_classes;         // +0x52C, the actor files that its actors use

 private:
    void read_named(data::FileReader& from);                              // what comes before the actors
    void read_groups(data::FileReader& from);                             // @ 0x00168078, 0x0019CEB0
    CEntity* read_actor(data::FileReader& from, ActorClasses& classes);   // null for a file that isn't there. @ 0x0018A560, with 0x001AC918
    CCharClass* use(const StringId& name, ActorClasses& classes);         // counted as used once by the scenario. @ 0x001BB5E0
};

// That of the game's level by that name, or null. @ 0x0059D3D8, 0x006B6334
const LevelPoint* point_of_level(const char* name);

}  // namespace msr::game
