// The Metroid fights of a level that are spread over several caves: which cave it is in now, and whether it is over. docs/arenas.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string_id.h"
#include "game/world/spawn_group.h"

namespace msr::game {

// What the blackboard keeps of it, in the level's section: "Arena_", its name and that.
StringId of_arena(const char* arena, const char* end);

// All its caves have a spawn group each, whose place in the level's list gives its name.
struct Arena {
    static constexpr uint32_t k3dsSize = 0x38;
    using Group = Handle<CSpawnGroupComponent>;
    explicit Arena(const StringId& name);            // @ 0x002A4590

    StringId m_name;                                 // +0x00
    std::vector<Group> m_groups;                     // +0x04
    StringId m_default{""};                          // +0x1C, the group that is the first; none: any of them
    Group m_selected;                                // +0x20, where it is
    bool m_all_dead = false;                         // +0x24
    // Where the blackboard has them, in the level's section.
    StringId m_kept_all_dead;                        // +0x28
    StringId m_kept_previous;                        // +0x2C, the name of the group before, a text
    StringId m_kept_selected;                        // +0x30, the same of the one now
    StringId m_kept_intro;                           // +0x34, it comes out of the wall, not from the spawn point that waits for her

    void begin();                                    // the level starts. @ 0x00180D8C
    void select_another();                           // @ 0x001A5AAC
    void select(CSpawnGroupComponent* next);         // null: none. @ 0x001C60E0
    CSpawnGroupComponent* group(const StringId& name) const;   // or null. @ 0x002A426C

 private:
    int32_t index_of(const StringId& name) const;    // the last for one that isn't there, -1 only when there are none. Inline in 0x001A5AAC
    uint32_t choose() const;                         // which is next. In 0x001A5AAC
};

// The Metroid is no longer at that place: the map forgets where it was, unless its fight is over or has come back there. @ 0x001E359C, less look_for_metroids()
void forget_place(const CSpawnGroupComponent& group);

// The scenario's.
class Arenas {
 public:
    void add(CSpawnGroupComponent& group);           // once, and none without an arena. @ 0x002A3D44
    void remove(CSpawnGroupComponent& group);        // @ 0x002A40C4
    void begin();                                    // @ 0x0015D704
    void last_died(const CSpawnGroupComponent& group);   // the fight is over. @ 0x002A417C
    Arena* find(const StringId& name);               // or null. @ 0x001F2398

    // From scripts.
    void set_default(const StringId& arena, const StringId& group);   // @ 0x002A4104
    void select(const StringId& arena, const StringId& group);        // @ 0x002A412C
    void select_another(const StringId& arena);      // @ 0x002A4234

 protected:                                          // for the test's sake alone
    std::vector<Arena> m_all;                        // +0x04
};

}  // namespace msr::game
