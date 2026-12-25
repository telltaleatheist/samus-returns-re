// The actor files that are read, by name. docs/actor-files.md.
#pragma once
#include <string>

#include "game/base/ordered_table.h"
#include "game/file/devices.h"
#include "game/world/actor_class.h"

namespace msr::game {

// The one at *0x0076F260, made at its first use. 0x70 bytes in the original.
class ActorClasses {
 public:
    explicit ActorClasses(const file::Registry& devices);              // @ 0x00184768
    ~ActorClasses();

    const OrderedTable<StringId, CCharClass*>::Node* first() const { return classes_.first(); }
    CCharClass* find(const StringId& name) const;                     // inline at 0x0018451C, 0x001C8540
    // The class of that name with one user more, read first if it isn't there yet. Null when it can't be read. @ 0x0018451C
    CCharClass* use(const StringId& name, const char* path = "");
    // Reads it, and with it those it needs, and keeps it. Without a path it is looked for. @ 0x001840E4, with 0x001A3A38
    CCharClass* load(const StringId& name, const char* path);

    // One user less. Without any it goes. @ 0x00184500, 0x00162FC8
    void let_go(CCharClass& of);
    void let_go(const StringId& name);

 private:
    // In the first of eight folders that has it; in the last without asking. @ 0x001A7B38
    std::string path_of(const char* name) const;

    const file::Registry& devices_;
    // +0x00 not kept, 24 bytes: a chain that nothing ported fills
    OrderedTable<StringId, CCharClass*> classes_{11};                 // +0x18
    // +0x48 not kept, 40 bytes: the store its nodes come from, 256 of them
};

extern ActorClasses* g_actor_classes;                                 // @ 0x0076F260; ours is there from the first level on

}  // namespace msr::game
