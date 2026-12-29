// A creature, a door, an item: anything that stands in a level. What it does is in its parts. docs/entities.md.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/handle.h"
#include "game/base/list.h"
#include "game/graphics/object_place.h"
#include "game/world/actor_class.h"
#include "game/world/component.h"

namespace msr::game {

// The parts an entity keeps at hand, in the original's order from +0x128 on. docs/entities.md.
enum class Way : uint8_t {
    kCallbacks, kLife, kPlayerLife, kCharacterLife, kEnemyLife, kInput, kScript, kTrigger, kMovement, kPlayerMovement, kSamusMovement,
    kMorphBallMovement, kEnemyMovement, kAnimation, kModelUpdater, kBillboard, kInterpolation, kAI, kPlayerInterpolation, kCamera,
    kPositionalSound, kAreaSound, kAttack, kGrab, kFaction, kInventory, kAIAttack, kFX, kTarget, kAINavigation, kCollision, kGun, kAim,
    kAudio, kAreaMusic, kFrozen, kSceneAnimation, kCount
};

class EntityLists;
class ScenarioEntities;

// vtable 0x006E0750
class CEntity : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x1C8;
    static CClass s_class;   // @ 0x00798904
    static void declare(Declare<CEntity>& d);            // what a script can ask of it and tell it. @ 0x00592AB0
    const CClass* get_class() const override { return &s_class; }

    CEntity() = default;                                 // @ 0x001E9910
    CEntity(const CEntity&) = delete;
    ~CEntity() override;                                 // @ 0x00593450

    void use_class(CCharClass& of);                      // one user more, and its numbers. @ 0x001D64CC
    void add(std::unique_ptr<CComponent> part);          // @ 0x001D6510
    void sort_parts();                                   // the greatest `order` first. @ 0x001D6808
    std::unique_ptr<CComponent> take_out(CComponent& part);   // the last takes its place. @ 0x001F94F4
    void start_parts();                                  // @ 0x001B9C68
    void prepare_parts();                                // @ 0x001E9814
    // It is taken into use. The first time it is told what the maker skipped (PartCall::skipped). Later, out of the store, it begins anew, and is
    // told all but what stays from the first time (PartCall::lasts). @ 0x0019B3C4
    void make_kept_calls();
    void put_away();                                     // into the store: whoever had a handle has none. @ 0x0019B728
    void show(bool visible);                             // or hide it. @ 0x001D6480
    void pre_begin_play();                               // the script last. @ 0x001B9AC0
    void begin_play();                                   // once, by the lists. @ 0x00156BFC
    void turn(bool to_on);                               // on or off. @ 0x001B9B64
    void enter(ScenarioEntities* to);                    // of the scenario, or, with null, of none; the parts are told. @ 0x001B9D10
    void step(EntityLists& lists, float delta);          // its parts' steps. @ 0x0019B850
    // Puts it there at once, and tells its parts. `corrected`: its movement may choose another place. @ 0x001D73E0
    void put_at(Vector3 to, bool corrected = false);
    void face(const Vector3& angles);                    // the same, in radians. @ 0x001D7200
    // For the part it names, or for all when it names none. A function of the part's class goes first. @ 0x001E9714
    void call(FunctionCall& given);

    // A script asks for something of it: the part of that name. @ 0x00592F00
    bool push_script_field(lua_State* L, const StringId& wanted) override;
    CComponent* part(const StringId& name) const;        // the first of that name, or null. @ 0x001E9878
    CComponent* way(Way which) const { return ways[static_cast<size_t>(which)]; }
    bool in_play() const { return !waits_for_group || group; }
    bool takes_steps() const { return !is_going && ((on && in_play()) || seconds_left >= 0); }   // inline at 0x0026DF1C
    bool is_out_of_view() const;                         // @ 0x001BBDC4
    float time_factor() const;                           // how fast its time goes, while Phase Drift slows it. @ 0x005E315C

    std::vector<CEntity*> triggers_in;   // +0x08, the triggers that it is in, the first it came into first; a chain there
    // +0x20 not kept, 24 bytes: the names of its class's sounds (docs/actor-files.md)
    uint32_t m38 = 1;                    // +0x38, bits, not known: 8 is set for Samus and the ball, and none for the third player
    StringId name;                       // +0x3C
    bool is_going = false;               // +0x40, it is deleted before the next step
    List<CComponent*> parts;             // +0x44
    CCharClass* actor_class = nullptr;   // +0x5C
    ScenarioEntities* group = nullptr;   // +0x60, the scenario that turned it on
    ObjectPlace place;                   // +0x64
    float mC0 = 0;                       // +0xC0
    float mC4 = 0;                       // +0xC4
    float mC8 = 0;                       // +0xC8
    Vector3 mCC{0, 0, 0};                // +0xCC
    float mD8 = 0;                       // +0xD8
    float mDC = 0;                       // +0xDC
    StringId made_by;                    // +0xE0, the name of the spawn point that did
    uint32_t mE4 = 0;                    // +0xE4, how often it was taken into use: from 1 on, one that is going can be taken out of the lists
    bool is_new = true;                  // +0xE8, until begin_play()
    bool steps_with_enemies = false;     // +0xE9, not with the others
    float owed = 0;                      // +0xEC, an enemy's seconds since its last step
    const ScenarioEntities* listed_by = nullptr;   // +0xF0, the scenario whose list it is of
    float seconds_left = -1.0f;          // +0xF4, until it goes (DelMeIn); -1: it stays
    bool was_placed = true;              // +0xF8; nothing ported asks or clears it
    // +0xFC not kept, 12 bytes: not known
    bool was_turned = true;              // +0x108, the same
    // +0x10C not kept, 12 bytes: not known
    bool m118 = false;                   // +0x118
    float drift_factor = 1.0f;           // +0x11C, how much Phase Drift slows it
    bool waits_for_group = true;         // +0x120, not in play until a group turns it on
    HandleLink<CEntity> m_link;          // +0x124
    HandleLink<CEntity> m_life;          // ours alone: for EntityPointer
    std::array<CComponent*, static_cast<size_t>(Way::kCount)> ways{};   // +0x128
    uint32_t steps_taken = 0;            // +0x1BC
    uint32_t steps_out_of_view = 0;      // +0x1C0, since it was last in view
    bool on = false;                     // +0x1C4
    bool sleeps = false;                 // +0x1C5, no part steps until it is in view; nothing ported sets it
    bool may_wake = true;                // +0x1C6; nothing ported clears it
    bool steps_always = false;           // +0x1C7, of an enemy: every step, in view or not; a gawron's ram sets it, and a gunzoo whose laser ends on the screen while it is off it

 private:
    // For scripts; docs/entities.md, "What a script can do with it".
    const StringId& its_name() const { return name; }    // @ 0x005E8704
    bool is_in_view() const;                             // its place is on the screen. @ 0x001BE710
    Vector3 its_place() const { return place.place(); }  // @ 0x005E86F0
    void set_place(const Vector3& to) { put_at(to); }    // @ 0x005E86FC
    Vector3 its_angles() const;                          // @ 0x005E8670
    void set_angles(const Vector3& to);                  // unlike face(), no part is told. @ 0x005E867C
    void play_loop(const char* sound, float volume, float nearest, float farthest, float pitch, bool stops_with_action);   // @ 0x00592854
    void stop_loop(const char* sound) { stop_loop_with_fade(sound, 0); }   // @ 0x00592948
    void stop_loop_with_fade(const char* sound, float seconds);            // @ 0x00592F50
    void delete_me();                                    // @ 0x00593024
    void delete_me_in(float seconds);                    // unless that is under way. @ 0x0059313C
    void enable() { turn(true); }                        // @ 0x00593044
    void disable() { turn(false); }                      // @ 0x0059319C
    void set_visible(bool visible) { show(visible); }    // @ 0x005926A0

    void take_numbers();                                 // its class's. @ 0x001D662C
    void find_ways(CComponent& added);                   // @ 0x001D6A00
    void close_ways(const CComponent& of);               // @ 0x0020A184
};

using EntityHandle = Handle<CEntity>;                    // @ 0x001EEBD4, 0x001C310C

// Where the original has a mere pointer. It has the entity in the store too, and only once that is deleted nothing.
class EntityPointer : public EntityHandle {
 public:
    EntityPointer(CEntity* to) : EntityHandle(to, to ? &to->m_life : nullptr) {}
};

// How fast time goes for all but the player: below 1 while Phase Drift slows it. @ 0x0070EBF8
extern float g_time_speed;

// Of 0x1A8290's flags; docs/entities.md has the others.
enum EntityFlag : uint8_t { kListed = 0x02, kBeginsPlay = 0x04, kFromStore = 0x08, kFlag118 = 0x10, kWaitsForGroup = 0x20, kInScenario = 0x40, kStaysOff = 0x80 };

// A part of that class, not told anything yet. Null when the original has no such component; one that isn't ported is an empty part. Inline at
// 0x001A8290 and 0x0026C724
std::unique_ptr<CComponent> make_component(const StringId& component);

// Whether the part is of that class. Nothing is of one that isn't ported.
bool is_of(const CComponent& part, const StringId& component);
// Whether it has a part for a script, which the original asks to call one: not ported itself.

// A new entity of that class, with its parts, told what the file says, at 0, 0, 0. Null without a class. Its name is that one or, if
// something in the lists has it, one like it. With kListed the lists own it, else the caller does. With kFromStore, and a class that the store has:
// one of those, with its own name, which the lists have, or null when all are in use. @ 0x001A8290, with 0x001A4C24
CEntity* make_entity(EntityLists& lists, const char* name, CCharClass* of, uint8_t flags);

}  // namespace msr::game
