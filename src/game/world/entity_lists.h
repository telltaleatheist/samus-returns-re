// The game object's lists of entities: those there are, those that come, and those that are taken out. docs/entities.md, "The lists".
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/world/entity.h"

namespace msr::game {

// Each with the name it had when it was added, by which it is looked for and removed, whatever its name is now.
class EntityTable {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;

    bool has(const StringId& name) const { return index_of(name) < m_names.size(); }
    CEntity* find(const StringId& name) const;           // the first of that name, or null. Inline in 0x001C5E0C
    void add(const StringId& name, CEntity* entity);     // @ 0x0015B14C
    void remove(const StringId& name);                   // the last takes its place. Inline in 0x0012F50C

    List<CEntity*> m_entities{256};      // +0x00, with the count (+0x08) and room (+0x0C) that both share
    List<StringId> m_names{256};         // +0x04

 private:
    uint32_t index_of(const StringId& name) const;
};

class EntityLists {
 public:
    enum Find : uint8_t { kWaitingToo = 0x04, kLeavingToo = 0x08 };

    EntityLists() = default;
    EntityLists(const EntityLists&) = delete;
    EntityLists& operator=(const EntityLists&) = delete;
    ~EntityLists();                                      // deletes those there are and those that come

    // Left out: flag 0x02, which looks among the scenario's too (0x001BB540). @ 0x001C5E0C
    CEntity* find(const StringId& name, uint8_t flags = 0) const;
    // That name, or, while something has it, the name up to its last _ and a number. @ 0x001E10B8
    std::string free_name(const char* wanted) const;

    void add(CEntity* entity);                           // from the next settle() on. @ 0x001C5CE8
    void remove(CEntity* entity);                        // the same; it isn't deleted. @ 0x001A4D48
    void settle();                                       // once a step. In 0x00116338

    EntityTable m_stepped;               // +0x018 of the game object
    List<CEntity*> m_enemies;            // +0x03C, which are among the stepped ones too
    EntityTable m_idle;                  // +0x0D4, never stepped
    std::vector<EntityHandle> m_leaving; // +0x1D4
    std::vector<CEntity*> m_waiting;     // +0x214

 private:
    bool is_taken(const std::string& name) const;
    void stay(const CEntity* entity);                    // @ 0x001A5528
    void stop_waiting(const CEntity* entity);
    void take_out(CEntity& entity);                      // @ 0x0012F50C
    void take_in();                                      // @ 0x001300D4
};

}  // namespace msr::game
