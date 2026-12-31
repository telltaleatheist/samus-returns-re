// A level's sub-areas (.bmssa): which groups of things, lights and packs belong to each part of the map. docs/sub-areas.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/data/pack_files.h"
#include "game/math/vector3.h"

namespace msr::file { class PackManager; }

namespace msr::game {

struct SurroundingsPreset;
class ActorClasses;
class Blackboard;
class CCharClass;
class ScenarioEntities;
struct LoadedAnimation;
struct ModelObject;

// What of a sub-area is turned on and off by itself, by number. 0x00147FAC
enum SubAreaPart : uint32_t { kWallsPart, kAreaLightsPart, kLightsPart, kAreaActorsPart, kSetupActorsPart, kSceneryPart, kActorsPart, kBlocksPart, kSubAreaPartCount };
constexpr uint32_t kAllSubAreaParts = 0xFF;      // a bit for each. 0x0017DC90

// One way a sub-area can be. What it leaves empty, the one called "Default" gives.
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

    // Turns one part on or off, unless it is so already, or is kept as it is. To be called until it says it is done.
    // `other`: what it has too isn't touched; null when there is none. @ 0x00147FAC
    bool turn(SubAreaPart part, bool on, bool even_if_kept, const SubAreaState* other = nullptr);
    void turn_all(uint32_t parts, bool on, bool even_if_kept, const SubAreaState* other = nullptr);   // @ 0x0018260C, done when it returns
    StringId group_of(SubAreaPart part) const;   // the one that is on, or else the one that it would turn on. In 0x00147FAC

    SubArea* m_area = nullptr;                   // +0x00
    StringId m_setup;                            // +0x04
    // The groups that are on.
    StringId m_actors;                           // +0x08
    StringId m_scenery;                          // +0x0C
    StringId m_blocks;                           // +0x10
    StringId m_area_lights;                      // +0x14
    StringId m_lights;                           // +0x18
    StringId m_area_actors;                      // +0x1C
    StringId m_setup_actors;                     // +0x20
    uint32_t m_kept = 0;                         // +0x24, a bit for each part that stays as it is
    uint32_t m_is_on = 0;                        // +0x28, a bit for each part
};

// The level's music by setup and sub-area (.bmsem): level_music.h.
struct MusicOfArea {
    static constexpr uint32_t k3dsSize = 0x40;
    StringId m_area;                             // +0x00
    StringId m_setup;                            // +0x04
    String m_music;                              // +0x08, a piece of music_keeper.h by its name; empty: none
    // +0x1C not kept, 36 bytes: how it comes and goes, after which other one; nothing looks at them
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

// How the camera goes from one of its shapes into another, when a script says so.
struct CameraChange {
    static constexpr uint32_t k3dsSize = 0x10;
    StringId m_from;                             // +0x00
    StringId m_to;                               // +0x04
    float m_seconds = 0;                         // +0x08, that it waits. Of both numbers, 0 or less: the usual one
    float m_interp = 0;                          // +0x0C, how fast it goes then
};

// What of the cartridge is there for a sub-area, by name.
struct SubAreaFiles {
    void clear() { m_actor_files.clear(), m_cutscenes.clear(), m_packs.clear(); }
    bool anything() const { return m_actor_files.size() || m_cutscenes.size() || m_packs.size(); }

    List<StringId> m_actor_files;
    List<StringId> m_cutscenes;
    List<StringId> m_packs;
};

class SubAreas {
 public:
    static constexpr uint32_t k3dsSize = 0x1C8;
    enum class Crossing : uint32_t { kNone, kSmooth, kFaded };

    // @ 0x001465BC, less opening the file, and less turning off and dropping what the last level had on (0x001619AC). False, and no sub-areas, for a
    // file that ends too early. `music` may be null.
    bool read(data::Bytes file, const StringId& scenario, const List<MusicOfKind>* music);
    // Each sub-area has the setup that the blackboard's section has for it, or the default one. Then the cameras' shapes are put to use.
    void start(Blackboard& board, uint32_t section);              // @ 0x00146058

    // Into a sub-area. From nowhere all of it is turned on at once; from another one it is a crossing. again: also when it is there already.
    // docs/sub-areas.md, "Crossing". @ 0x00145920
    void enter(SubAreaState& state, bool again);
    void step(float seconds);                                     // goes on with a crossing. @ 0x00146300, and in 0x00145D28
    void drop_crossing();                                         // the level ends: one that is under way is over
    void leave_before();                                          // the camera no longer sees the one before: it is turned off. @ 0x002DFB98
    // That sub-area has another setup from now on, also on the blackboard if `kept`; nothing when there is none of that name. The one she is in: what the
    // two setups don't share is turned off and on at once, or she goes into it again, which may be a faded crossing. @ 0x002DF470
    void change_setup(const StringId& area, const StringId& setup, bool kept, bool enters_again);
    void prefer(Crossing how) { m_preferred = how; }              // from now on: kFaded, each is; else as before. 0x00245014
    // All of its parts on or off. Nothing when there is none of that name. @ 0x002DF08C
    void turn_area(const StringId& area, bool on, bool even_if_kept);
    // Where she goes in a faded crossing. All 0 when she isn't taken along.
    struct Walk {
        Vector3 from{0, 0, 0};                   // +0x34
        // +0x40 not kept, 12 bytes: her place less the camera's, of which only the side counts
        Vector3 farthest{0, 0, 0};               // +0x4C, where she got
        uint32_t steps_left = 0;                 // +0x58, that it stays black before the files change
        float angle = 0;                         // +0x5C, the way she looked
    };
    const Walk& walk() const { return m_walk; }
    Crossing crossing() const { return m_crossing; }
    Crossing preferred() const { return m_preferred; }
    bool is_entered_again() const { return m_before == m_now; }
    void turn_scenery_on();                                       // in 0x00145B90, of all of them, to stay; only with m_all_scenery

    // Works out what must come and may go for that sub-area, by what is there. If one actor file differs, all of them, the cutscenes and the packs go and
    // come again; a sub-area without packs leaves the packs as they are. @ 0x001615F8, with 0x00182450 and 0x0018210C
    void plan_files(const SubAreaState& to, const ScenarioEntities* scenario, const data::PackSets& sets);
    void forget_plan() { m_come.clear(), m_go.clear(); }          // in 0x00145920
    void change_files(file::PackManager& packs, ActorClasses& classes);   // does it. @ 0x0015FEA4
    void drop_files(file::PackManager& packs);                    // all of them, as the level ends. In 0x001619AC
    const SubAreaFiles& coming() const { return m_come; }
    const SubAreaFiles& going() const { return m_go; }
    const SubAreaFiles& loaded() const { return m_loaded; }

    // The first whose setup, as it is now, has that shape among its cameras, unless they wait. Null when none has.
    SubAreaState* with_camera(const StringId& shape);             // @ 0x0014648C

    // Into the sub-area that has it, if one has. A crossing that is under way ends first. True: a smooth one is under way now. @ 0x002DFA04
    bool follow_camera(const StringId& shape);
    // The camera is held in that shape from now on, and its sub-area entered at once; or no longer.
    void hold_camera(const StringId& shape);                      // @ 0x002DF108
    void let_camera_go();                                         // @ 0x002DF160
    void set_camera_change(const CameraChange& change);           // in place of the one from and to the same. @ 0x002DFAE0
    CameraChange camera_change(const StringId& from, const StringId& to) const;   // all 0 when none was set. @ 0x005AB358

    // Those parts of that sub-area stay as they are from now on, or no longer: then those of the one that is entered, and in a crossing of the one
    // before, are turned on again, and any other's off. Nothing when there is none of that name. @ 0x001A6D74
    void keep(const StringId& area, uint32_t parts, bool kept);

    SubAreaState* find(const StringId& area);                     // null when there is none of that name
    const SubAreaState* now() const { return m_now; }             // null until one is entered
    SubAreaState* begin() { return m_states.begin(); }
    SubAreaState* end() { return m_states.end(); }
    List<SubArea>& areas() { return m_areas; }

    List<CameraChange> m_camera_changes;         // +0x1A4
    bool m_camera_is_held = false;               // +0x1BC
    StringId m_camera_held_in;                   // +0x1C0, the shape that it is held in, wherever the player goes
    bool m_all_scenery = false;                  // +0x1C4, nothing was seen to set it

 private:
    // A setup that only the music knows becomes a copy of the default one, with its name.
    void add_setups_of(const List<MusicOfKind>& music);           // @ 0x0015F054

    void drop_twins(file::PackManager& packs);                    // "_discardables" of what is loaded, and what nobody uses. @ 0x0015E694

    // The parts of one that are turned on or off, a few in each step.
    struct Turning {
        uint32_t part = 0;                       // +0x0C, the next
        SubAreaState* state = nullptr;           // +0x10, null when nothing is being turned
        SubAreaState* other = nullptr;           // +0x14
        bool on = false;                         // +0x18
        bool even_if_kept = false;               // +0x19
    };
    void cross_faded();                          // @ 0x0015E008
    void step_faded();                           // in 0x00145D28
    void arrive();                               // black: the one before goes, the files change, the new one comes. @ 0x0015F8F4
    void let_player_go();                        // she hears her controls again; inline in 0x002DFA04, 0x00145D28 and 0x0015F8F4
    void cross_smoothly();                       // @ 0x0015E4C0
    std::vector<uint32_t> differing_lights(bool coming) const;   // that only what is entered has, or only the one before. @ 0x00162364
    void fade_lights(float seconds);             // in 0x00145D28
    void end_smooth(const SubAreaState* next);   // before that one is entered, or null. @ 0x002DF800
    void start_turning(const Turning& what);     // what is being turned is done at once first
    void step_turning();                         // @ 0x00146318

    void change_parts(SubAreaState& state, const SubAreaSetup* from, const SubAreaSetup* to);   // @ 0x002DFBB8, for each part that is on

    Crossing m_preferred = Crossing::kNone;      // +0x00
    // +0x04 not kept, 4 bytes: how the last crossing ended
    Crossing m_crossing = Crossing::kNone;       // +0x08
    Turning m_turning;
    float m_camera_change = 0;                   // +0x1C, how fast the camera's speed changed before it was slowed for this one; 0: it wasn't
    // +0x20 not kept, 20 bytes: nothing was seen to use them
    Walk m_walk;
    SubAreaFiles m_go, m_come;                   // +0x060: actor files that go, that come; cutscenes that come, that go; packs that go, that come
    SubAreaFiles m_loaded;                       // +0x0F0
    SubAreaState* m_now = nullptr;               // +0x138
    SubAreaState* m_before = nullptr;            // +0x13C
    List<SubAreaState> m_states;                 // +0x140
    List<SubArea> m_areas;                       // +0x158
    // The lights that a smooth crossing fades, by the hashes of their names.
    std::vector<uint32_t> m_lights_coming;       // +0x170
    std::vector<uint32_t> m_lights_going;        // +0x188
    float m_lights_time = 0;                     // +0x1A0, in seconds
};
extern SubAreas* g_sub_areas;                    // @ 0x0076F240

// The group for a part other than the walls: the setup's, or the sub-area's for one that the setup has no name for. Empty without a setup.
StringId group_of_part(const SubArea& area, const SubAreaSetup* setup, SubAreaPart part);

// The actors that are in no group of any setup, in a group of their own. Without any there is no such group. @ 0x0015E808
void gather_loose_actors(SubAreas& sub_areas, ScenarioEntities& scenario);
const StringId& loose_actors();                  // @ 0x00705AA0, that group's name

// In the level's shapes (level_shapes.h). Nothing without a level.
void use_camera_shape(const StringId& name);     // 0x00179BBC, unless it is in use already
void stop_camera_shape(const StringId& name);    // 0x0059DD90, no longer in use
void settle_camera_shapes();                     // 0x001D2248

// Of a sub-area as it is now, in the order they are loaded.
List<StringId> actor_files_of(const SubAreaState& state, const ScenarioEntities* scenario);   // @ 0x001A6E80
List<StringId> packs_of(const SubAreaState& state, const data::PackSets& sets);               // @ 0x00181F38

// What entering one does to the level; level_loading_steps.cpp. The ones that give back a bool are to be called until it is true.
// The level's look of that name, or its first; one that is there already only `again`. @ 0x00164658, without the hold that a script can put on it
void choose_look(const StringId& look, bool again, bool at_once);
const SurroundingsPreset* look_there_is();           // the level's of the name that the surroundings have, or its first; null without any. @ 0x001A9718
StringId look_of_sub_area();                         // of the one that Samus is in; empty without one. @ 0x005AB424
void enter_surroundings(const SubAreaState& state, bool at_once, bool again = false);   // 0x0015E3BC: the look, the sounds and the music
void keep_setup(const StringId& key, const StringId& setup);        // in 0x00161E08: on the level's part of the blackboard
// The shape that the camera keeps to, and another one that has the camera's place in it. Empty when there is none. In 0x002DF470
StringId camera_region();
StringId other_camera_region();
bool camera_plays_file();                                    // in 0x00145920: then no files come or go for a sub-area
bool plan_sub_area_files(SubAreas& all, const SubAreaState& to);    // true: something comes or goes
void change_sub_area_files(SubAreas& all);
// Of a faded crossing.
struct CrossingPlayer {                                      // who plays (0x001A5654)
    bool is_there = false, is_samus = false;                 // Samus, not the ball
    bool is_led = false;                                     // the entity has a movement and an input part
    Vector3 place{0, 0, 0}, angles{0, 0, 0};
    float stick_x = 0;                                       // as the player holds it
};
CrossingPlayer crossing_player();
void put_crossing_player(const Vector3& to);
void face_crossing_player(const Vector3& angles);
void deafen_crossing_player(bool deaf);                      // to all controls
void guard_crossing_player(bool guarded);                    // she loses no life, but is hit all the same
void lead_crossing_player(float stick_x);                    // as if the stick were held so
void free_crossing_player();                                 // the stick is the player's again
void relax_crossing_player();                                // in 0x0015F8F4: a step of the movement, and "relax" begins; not while going up or down
Vector3 stop_crossing_camera();                              // off, and where it is. In 0x0015E008
void start_crossing_camera();                                // on again, and at once where it should be. In 0x0015F8F4
struct CrossingFade {
    bool runs = false;                                       // 0x0019DBC0, also while it only waits
    bool is_out = false;                                     // 0x0019DBB0, from the start of the way to black
};
CrossingFade crossing_fade();
void fade_crossing_out();                                    // in 0x0015E008
void fade_crossing_in();                                     // in 0x0015F8F4
// Slows the camera for a moment and gives how fast its speed changed before that; 0 without a camera. In 0x00146318
float slow_camera();
void use_level_walls(const StringId& name);                  // @ 0x00178FCC, which also keeps the name
// `staying`: what that group has too isn't touched; null when there is none.
bool turn_scenery_group(const StringId& name, bool on, const StringId* staying);   // 0x001D6224, 0x00175AF8: scenery or lights
bool scenery_group_is_on(const StringId& name);      // @ 0x005E0718
// The lights that one of the two groups has and the other hasn't, `of_second`: the second.
void add_differing_lights(const StringId& first, const StringId& second, bool of_second, std::vector<uint32_t>& names);   // 0x0017AC94
void set_light_strength(uint32_t name, float strength);      // 0x00156AE4
void lock_take_packs(const StringId& pack, bool locked);     // while they are locked nothing in them is found. @ 0x0019CBA0
void have_light_follow(const StringId& light, const ModelObject* model, const StringId& material, uint32_t color);   // @ 0x0059173C
const float* scenery_color(const StringId& model, const StringId& material, uint32_t color);   // four numbers, or null. @ 0x00591788
void turn_level_thing(const StringId& name, bool on);        // of the scenery. @ 0x001B7A8C
void leave_out_scenery(const StringId& name, bool out, bool again);                // @ 0x0059166C, with 0x00581D50
void animate_scenery(const StringId& model, const LoadedAnimation& by);            // @ 0x00581DE0
bool turn_actor_group(const StringId& name, bool on, const StringId* staying);     // @ 0x001789EC, 0x00178C28, 0x001795A4, 0x001798B4
bool turn_block_group(const StringId& name, bool on, const StringId* staying);     // 0x00188D74, 0x00166038
// In the change of files, in its order.
void let_effects_go();                                       // 0x0014322C
void drop_cutscene(const StringId& name);                    // 0x00184680
void let_stored_entities_go(const StringId& actor_file);     // 0x00185390, with those of the files it needs
void forget_stored_entities(const StringId& actor_file);     // 0x00184980
void let_all_stored_entities_go();                           // 0x00185488
void end_filmed_camera();                                    // the same, first or not, in 0x001619AC
void stop_filmed_camera();                                   // 0x0018267C to 0x001627AC
void settle_scenario();                                      // 0x001581D0
void free_put_off_drawing();                                 // 0x00156A1C, 0x0013EFC8
void store_entities(const List<CCharClass*>& of);            // 0x00163998
void load_cutscene(const StringId& name);                    // 0x00163048
void settle_level_shapes();                                  // @ 0x00179C3C, 0x00179E70

}  // namespace msr::game
