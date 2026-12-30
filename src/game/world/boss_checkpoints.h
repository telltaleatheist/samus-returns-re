// Where Samus comes back to when she dies in a boss's fight, or after she has left it: the object at *0x0076F328. docs/checkpoints.md, "Before a boss".
#pragma once
#include <vector>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/engine/game_object.h"
#include "game/world/entity.h"

namespace msr::game {

class BossCheckpoints {
 public:
    virtual ~BossCheckpoints() = default;

    static constexpr const char* kBefore = "BeforeEnterBossBattle";
    static constexpr const char* kAfter = "AfterExitBossBattle";

    // She is where a fight may begin, by a script: two start points and up to three groups whose creature it may be. The game now is set aside for it. @ 0x003A3B4C
    void near(const char* before, const char* after, const char* group, const char* second, const char* third);
    void fight_began(const StringId& group);         // with a boss that has all its life: what was set aside is the checkpoint. @ 0x003A3CE4
    void boss_died();                                // @ 0x003A412C, with 1
    void arrived(const StringId& start_point);       // she was put there. @ 0x001663E4

    // The doors of the room where the larvae of Area 10 are (larva_ai.h): shut until all have died that come from these points. While any are shut, others stay as they are. @ 0x003A4164
    void shut_doors(const std::vector<EntityHandle>& doors, const std::vector<EntityHandle>& points);
    void open_doors_if_all_died();                   // one has. @ 0x003A39D4
    void open_doors();                               // by a script too. @ 0x003A38EC, 0x003A38E8
    void forget_doors();                             // she died. @ 0x003A3984

    String m_before{""};                             // +0x00, the start point after a death in the fight
    String m_after{""};                              // +0x14, and once she has left the fight
    String m_boss{""};                               // +0x28, the group of the last one that she fought
    std::vector<EntityHandle> m_points;              // +0x3C, a list with room for three in the original, as the doors are
    bool m_is_dead = false;                          // +0x4C, that boss
    std::vector<EntityHandle> m_doors;               // +0x50

 protected:
    // Virtual for the test's sake alone.
    virtual void keep(const char* key, const String& start_point, const GameObject::Keeping& how);
};

BossCheckpoints& boss_checkpoints();

}  // namespace msr::game
