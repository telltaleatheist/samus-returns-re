// Bombs and other short-lived things, made ahead and used again. docs/entities.md, "The store".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/list.h"
#include "game/base/ordered_table.h"
#include "game/base/string_id.h"

namespace msr::game {

class ActorClasses;
class CCharClass;
class CEntity;
class EntityLists;

// The one at *0x0076F270, made at its first use. 0x30 bytes in the original.
class EntityStore {
 public:
    EntityStore(EntityLists& lists, ActorClasses& classes);        // @ 0x00163ACC
    EntityStore(const EntityStore&) = delete;
    ~EntityStore();                                                // before the lists and the classes. @ 0x00134E8C

    // As many of a class as its file says, unless its name is known already. With `with_needed` those that its file needs too.
    // @ 0x00184CE4
    void make(CCharClass& of, bool with_needed);
    void make_all(const List<CCharClass*>& of);                    // each with those it needs, for a level. @ 0x00163998
    void make_of_each_class();                                     // of all that are read. @ 0x0014A814

    bool has(const StringId& name) const { return m_kept.find(name) != nullptr; }   // @ 0x001C86B0
    int32_t at_rest(const StringId& name) const { const auto* const node = m_kept.find(name); return node ? node->value->at_rest : 0; }   // @ 0x003300CC
    // One that is at rest begins anew, and comes into the lists and the scenario. Null when all are in use. @ 0x001C86C4
    CEntity* take(const StringId& name);
    bool rests(const CEntity& entity) const;                       // it is one of these at rest. @ 0x0032FFA4
    // In place of deleting it. False for one that isn't of the store. @ 0x00163814
    bool put_back(CEntity& entity);

    bool delete_used(const StringId& name);                        // later, those in use, and of what it needs. True: there were some. @ 0x00185390
    void forget(const StringId& name);                             // the same, and all at rest at once. @ 0x00184980
    void forget_unused();                                          // each whose class nobody else uses, until none is left. @ 0x00185488

    // For tests.
    struct Row {
        static constexpr uint32_t k3dsSize = 0x0C;
        bool at_rest;                                              // +0x00
        // +0x04 not kept, 4 bytes: when it was taken; nothing found reads it
        CEntity* entity;                                           // +0x08
    };
    struct Kept {                                                  // a table's node and what is in it, 0x30 bytes
        int32_t at_rest;                                           // +0x08
        std::vector<Row> rows;                                     // +0x0C
    };
    const OrderedTable<StringId, Kept*>& kept() const { return m_kept; }

 private:
    void let_go(Kept& kept);                                       // @ 0x00163A24
    void drop(const StringId& name, Kept& kept);

    EntityLists& m_lists;                                          // these two ours alone: the original has one of each
    ActorClasses& m_classes;
    OrderedTable<StringId, Kept*> m_kept{11};                      // +0x00
};

extern EntityStore* g_entity_store;                                // @ 0x0076F270; ours is there from the first level on

}  // namespace msr::game
