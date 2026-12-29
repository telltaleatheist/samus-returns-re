// When a level's creatures come: an entity of the level's list that has this part has spawn points (spawn_point.h), and an area. While Samus is in
// it, their creatures are there. docs/spawning.md.
#pragma once
#include <memory>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string_id.h"
#include "game/collision/collider.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

class CSpawnPointComponent;
class Scenario;

// vtable 0x006D5304
class CSpawnGroupComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1D8;
    static CClass s_class;   // @ 0x0079A818
    static void declare(Declare<CSpawnGroupComponent>& d);           // @ 0x003875F4
    const CClass* get_class() const override { return &s_class; }

    CSpawnGroupComponent() = default;                                // @ 0x00389598
    ~CSpawnGroupComponent() override;                                // @ 0x003898C0

    void set_scenario_params(MemoryStream& given) override;          // @ 0x00387700
    void entered(ScenarioEntities& scenario) override;               // its points' actor files have a user more. @ 0x00387FA8
    void left(ScenarioEntities& scenario) override;                  // @ 0x003885B4
    void pre_begin_play() override;                                  // @ 0x003871F4
    void begin_play() override;                                      // @ 0x00388D04
    void player_is_reset(Blackboard& kept) override;                 // whether it had begun, and how many had died. @ 0x00387FE0
    int32_t call(FunctionCall& given) override;                      // @ 0x00388D64
    void step(float delta) override;                                 // @ 0x00388BC0
    void turned_on() override;                                       // @ 0x00388D24
    void turned_off() override { player_is(false); }                 // or its sub-area is left. @ 0x003881D8

    void add(CSpawnPointComponent& point);                           // @ 0x003872A8
    void forget(const CSpawnPointComponent& point);                  // ours alone: that one goes
    void begin();                                                    // "EnableSpawnGroup". @ 0x001E2240, 0x0038747C
    void stop();                                                     // "DisableSpawnGroup". What is there stays. @ 0x001E2340, 0x003875CC
    const char* arena() const { return m_arena.c_str(); }            // @ 0x005E5A0C
    void creature_came(CEntity& creature);                           // one of its points made it. @ 0x00216BC4
    void creature_died(const CEntity& creature);                     // the same. @ 0x00386C7C
    void belongs(CEntity& thing);                                    // to one of them, and goes with them. @ 0x00386B64
    void drop_is_gone();                                             // what one of them dropped was taken, or went. @ 0x00165F2C
    bool touches_player() const;                                     // its area does. @ 0x001F3480
    void player_is(bool inside);                                     // @ 0x003881E0

    HandleLink<CSpawnGroupComponent> m_link;         // +0x04
    std::vector<CSpawnPointComponent*> m_points;     // +0x30, in the order they came
    std::vector<EntityHandle> m_made;                // +0x48
    std::vector<EntityHandle> m_belongings;          // +0x60, what else is of its creatures, such as a trail
    bool m_on = false;                               // +0x78, it has begun
    bool m_again = false;                            // +0x79, it makes one after the other, for as long as Samus is there
    bool m_no_limit = false;                         // +0x7A, the two "most" don't count
    bool m_is_kept = false;                          // +0x7B, on the blackboard, whether it has begun and how many died
    bool m_begins_by_itself = false;                 // +0x7C
    bool m_makes_none = false;                       // +0x7D, for now: scripts say so (0x002343E0, 0x00236FF4)
    // +0x80 not kept, 20 bytes: a text; nothing found reads it
    float m_since_began = 0;                         // +0x94, seconds, while it makes one after the other
    float m_since_made = 0;                          // +0x98, the same, while it may have more
    float m_pause = 0;                               // +0x9C, seconds, between two, or until the dead come again
    float m_left_at = -1.0f;                         // +0xA0, the game's time when Samus last went out
    int32_t m_first = 0;                             // +0xA4, so many at once as she comes in
    int32_t m_count = 0;                             // +0xA8, how many it made, less those that were taken away alive
    int32_t m_most = 0;                              // +0xAC, of them; 0: any number
    int32_t m_most_at_once = 0;                      // +0xB0, the same
    int32_t m_there = 0;                             // +0xB4
    bool m_waits_for_others = false;                 // +0xB8, it makes no other while the next number isn't 0
    int32_t m_others = 0;                            // +0xBC, what its creatures dropped and nobody took (flying_drops.h)
    std::unique_ptr<Collider> m_area;                // +0xC0
    bool m_area_is_levels = false;                   // ours alone: its shape is one of the level's list, which deletes it. Colliders keep that at their +0x8B
    bool m_player_inside = false;                    // +0xC4
    // +0xC5 not kept, 3 bytes: whether it calls the functions of scripts that +0xCC names
    StringId m_arena;                                // +0xC8, the fight that it is a cave of (arenas.h), or empty
    // +0xCC not kept, 268 bytes: twelve names of functions, for what happens to it, and who else hears of that
    StringId m_was_on;                               // +0x1D0, on the blackboard by this name
    StringId m_deaths;                               // +0x1D4, the same

 private:
    Scenario* scenario() const;                      // the level that it is in, or null
    bool may_have_more() const;                      // inline in 0x001F35C8 and 0x002041A0
    void make_from_each();                           // @ 0x001F35C8
    void make_in_turns(bool as_she_comes);           // @ 0x002041A0
    void take_away(CEntity& creature);               // @ 0x00387E98
    void ended();                                    // @ 0x001F337C
    void keep_whether_on();                          // @ 0x001F37B8
    void keep_death();                               // one more. @ 0x00388768
};

}  // namespace msr::game
