// The entities that the scenario has turned on, and its groups, which turn many on or off at once. docs/entities.md, "The scenario's".
#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "game/base/string_id.h"
#include "game/world/entity.h"

namespace msr::game {

class CBombMovement;
class CMissileMovement;
class CPickableItemComponent;
class CPositionalSoundComponent;
class CWeaponMovement;
class EntityLists;

// The part of the scenario (scenario.h) that everything else needs to know.
class ScenarioEntities {
 public:
    using Handles = std::vector<EntityHandle>;
    using Pointers = std::vector<EntityPointer>;

    explicit ScenarioEntities(EntityLists& of_game) : m_lists(&of_game) {}
    ScenarioEntities(const ScenarioEntities&) = delete;

    void add(CEntity* entity);                           // at once: it is in play. @ 0x001D7F6C
    void remove(CEntity* entity);                        // the same, no longer. @ 0x00157370
    void add_later(CEntity& entity);                     // by the next settle(). @ 0x001EB3F0
    void remove_later(CEntity& entity);                  // by the next settle(). @ 0x0019D528
    void settle();                                       // @ 0x001581D0, 0x00140630
    // All of a group in, or out, of here and the game's lists. To be called once a step until it says it is done: it queues them, and
    // while the queue isn't empty it goes on with that, whatever the name. @ 0x001789EC, 0x00178C28
    bool turn_group(const StringId& name, bool on);
    // The same, but for what the group `staying` has too. Both go by the names' hashes: another order gives what the original gives.
    // `all_that_spawn`: spawn points and spawn groups are turned all the same. @ 0x001795A4, 0x001798B4
    bool turn_group(const StringId& name, bool on, const StringId& staying, bool all_that_spawn);
    Handles& make_group(const StringId& name);           // an empty one, in the place of one with its name. @ 0x0019CEB0
    const Handles* find_group(const StringId& name) const;   // null when there is none. @ 0x001BED4C
    CEntity* find(const StringId& name) const;           // among the actors. @ 0x001BB540

    static constexpr size_t kRoom = 256;                 // of the next three lists each (0x00158908)
    std::vector<std::pair<StringId, Handles>> m_groups;  // +0x384, a hash table
    Pointers m_inside;                                   // +0x0E8
    Pointers m_arriving;                                 // +0x128, by the next settle()
    Pointers m_leaving;                                  // +0x168
    Pointers m_triggers;                                 // +0x1A8, those in it that are triggers, in the order they came
    Pointers m_unlisted;                                 // ours alone: those in it for which m_inside had no room
    std::vector<CBombMovement*> m_bombs;                 // +0x20C, those in it, a chain there
    std::vector<CMissileMovement*> m_missiles;           // +0x24C, the same for hers
    std::vector<CPickableItemComponent*> m_hidden_items; // +0x2A0, those in it that lie behind a block, a chain there
    std::vector<CPositionalSoundComponent*> m_placed_sounds;   // +0x2D0, those in it
    Handles m_actors;                                    // +0x514, of the level's list
    std::vector<CWeaponMovement*> m_in_flight;           // +0x544, the bombs and her missiles in it, in the order they came, a chain there

 protected:
    EntityLists* m_lists;                                // ours alone: the game object's

 private:
    struct Change {
        EntityPointer entity;
        bool adds;
        bool of_game;                                    // the game's lists, else these
    };
    bool go_on();                                        // with the queue; true: all of the group is done
    void change(CEntity& entity, bool adds, bool of_game);   // @ 0x0019D648
    void make(const Change& change);
    bool step_queue();                                   // true: it is empty. @ 0x0019D878

    std::vector<Change> m_queue;                         // +0x070
    uint32_t m_next = 0;                                 // +0x088, of the queue
    bool m_takes_group = true;                           // +0x08C
};

}  // namespace msr::game
