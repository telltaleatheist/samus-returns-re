// Where Samus comes back to when she dies in a boss's fight, or after she has left it: the object at *0x0076F328. docs/checkpoints.md, "Before a boss".
#pragma once
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/engine/game_object.h"

namespace msr::game {

// Left out: the doors and the names of two bosses that nothing ported tells it of (+0x3C, +0x50, by 0x003A4164), so also what lets those go (0x003A3984) and opens them for a script (0x003A38E8).
class BossCheckpoints {
 public:
    virtual ~BossCheckpoints() = default;

    static constexpr const char* kBefore = "BeforeEnterBossBattle";
    static constexpr const char* kAfter = "AfterExitBossBattle";

    // She is where a fight may begin, by a script: two start points and up to three groups whose creature it may be. The game now is set aside for it. @ 0x003A3B4C
    void near(const char* before, const char* after, const char* group, const char* second, const char* third);
    void fight_began(const StringId& group);         // with a boss that has all its life: what was set aside is the checkpoint. @ 0x003A3CE4
    void boss_died();                                // @ 0x003A412C, with 1
    void arrived(const StringId& start_point);       // she was put there. In 0x0014C0C0

    String m_before{""};                             // +0x00, the start point after a death in the fight
    String m_after{""};                              // +0x14, and once she has left the fight
    String m_boss{""};                               // +0x28, the group of the last one that she fought
    bool m_is_dead = false;                          // +0x4C, that one

 protected:
    // Virtual for the test's sake alone.
    virtual void keep(const char* key, const String& start_point, const GameObject::Keeping& how);
};

BossCheckpoints& boss_checkpoints();

}  // namespace msr::game
