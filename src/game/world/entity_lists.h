// The game object's lists of entities: those there are, those that come, and those that are taken out; and their step. docs/entities.md, "The lists".
#pragma once
#include <array>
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
    void forget(const CEntity& entity);                  // under whatever name

    List<CEntity*> m_entities{256};      // +0x00, with the count (+0x08) and room (+0x0C) that both share
    List<StringId> m_names{256};         // +0x04

 private:
    uint32_t index_of(const StringId& name) const;
};

class EntityLists {
 public:
    enum Find : uint8_t {
        kScenarioToo = 0x02,
        kWaitingToo = 0x04,
        kLeavingToo = 0x08,
        kAsScripts = kScenarioToo | kWaitingToo   // *0x00705100, which the scripts' functions and the menus read
    };

    explicit EntityLists(const float& game_time) : m_game_time(&game_time) {}
    EntityLists(const EntityLists&) = delete;
    EntityLists& operator=(const EntityLists&) = delete;
    ~EntityLists();                                      // deletes those there are and those that come

    CEntity* find(const StringId& name, uint8_t flags = 0) const;   // @ 0x001C5E0C
    // That name, or, while something has it, the name up to its last _ and a number. @ 0x001E10B8
    std::string free_name(const char* wanted) const;

    void add(CEntity* entity);                           // from the next settle() on. @ 0x001C5CE8
    void remove(CEntity* entity);                        // the same; it isn't deleted. @ 0x001A4D48
    void delete_later(CEntity& entity);                  // by the next settle(). @ 0x0018002C
    void settle();                                       // once a step. @ 0x00116338
    void delete_those_going();                           // the part of it that deletes, or puts back in the store. @ 0x0014428C
    void delete_those_waiting();                         // the same, as a level is left, but for the camera. @ 0x001447DC
    void delete_all_but_players();                       // at once, the camera too, as the title or play is left. @ 0x0013313C

    // change_player: another may play from there on (player_change.h). place_ear: where the level is heard from, unless a cutscene plays.
    // Everyone's step: the player's, the camera's, the others', the enemies'. Without a player only the main menu has the last two.
    // @ 0x0026DBD4
    void step(float delta, bool with_camera, bool in_main_menu, bool (*cutscene_is_playing)(), void (*change_player)(),
              void (*place_ear)(const CEntity& camera, const CEntity& player));
    bool is_a_player(const CEntity& entity) const {      // the first or the second. @ 0x001D8124
        return &entity == m_first_player.get() || &entity == m_second_player.get();
    }
    CEntity* camera();                                   // the entity with a camera, or null. @ 0x00144CE8
    float game_time() const { return *m_game_time; }

    EntityTable m_stepped;               // +0x018 of the game object
    List<CEntity*> m_enemies;            // +0x03C, which step each time; they are among the stepped ones too
    std::array<List<CEntity*>, 4> m_enemy_groups;   // +0x058, the enemies out of view, of which one group steps at a time
    uint32_t m_enemy_turn = 0;           // +0x0D0, the group that does next
    EntityTable m_idle;                  // +0x0D4, never stepped
    EntityHandle m_first_player;         // +0x0F0, Samus; players.h makes the three
    EntityHandle m_second_player;        // +0x0F4, the ball
    EntityHandle m_third_player;         // +0x0F8, the one of "samuszerolow"
    EntityHandle m_player;               // +0x0FC, the one that plays now
    EntityHandle m_boss;                 // the last boss that came out of the store: +0x90 of the object at *0x0076F228
    std::vector<CEntity*> m_going;       // +0x194
    std::vector<EntityHandle> m_leaving; // +0x1D4
    std::vector<CEntity*> m_waiting;     // +0x214
    ScenarioEntities* m_scenario = nullptr;   // +0x318; nothing ported sets it
    bool m_player_is_stepping = false;   // +0x1858

 private:
    bool is_taken(const std::string& name) const;
    void stay(const CEntity* entity);                    // @ 0x001A5528
    void stop_waiting(const CEntity* entity);
    void take_out(CEntity& entity);                      // @ 0x0012F50C
    void take_in();                                      // @ 0x001300D4
    bool drop_enemy(CEntity& entity);                    // from the first list that has it, if one does. @ 0x0014E030
    void step_enemies(float delta);                      // @ 0x003D7A0C
    void step_enemy(CEntity& enemy, float delta);        // inline there, twice

    const float* m_game_time;            // ours alone: where the game object keeps it, at +0x1860
    EntityHandle m_camera;               // +0x410
};

}  // namespace msr::game
