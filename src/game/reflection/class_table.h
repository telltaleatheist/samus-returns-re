// Every class by its name, for what is made from a name in a file or a script. docs/reflection.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/reflection/class.h"

namespace msr {

class ClassTable {
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    struct Node {
        static constexpr uint32_t k3dsSize = 0x0C;
        StringId name;                       // +0x00
        const CClass* record;                // +0x04
        Node* next;                          // +0x08, in the same bucket
    };

    ClassTable() { buckets_.resize(1000); }  // @ 0x001A5820
    ~ClassTable();
    ClassTable(const ClassTable&) = delete;
    ClassTable& operator=(const ClassTable&) = delete;

    void add(const CClass* type);            // inline at 0x0011E3E0
    // The class of that name, or null.
    const CClass* find(uint32_t hash) const;                                             // @ 0x00275908
    const CClass* find(const StringId& name) const { return find(name.hash()); }         // @ 0x001C5FB4
    const CClass* find(const String& name) const { return find(name.hash()); }           // @ 0x001E15D8

 private:
    List<Node*> buckets_;                    // +0x00
    // +0x18 not kept, 8 bytes: the first bucket in use and its first class, for going through them all
    // +0x20 not kept, 4 bytes, the allocator: ours uses new
    // +0x24 not kept, 4 bytes: the tag its memory is counted under
    // +0x28 not kept, 48 bytes: how many it holds, and the store its nodes come from, 1000 of them
};

// The one with every ported class, which build_classes fills.
const ClassTable& class_table();             // @ 0x001A5820, at its first use

}  // namespace msr
