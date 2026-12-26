// The creatures that may attack, and how far from their target each is: the object at *0x0076F228. docs/attacks.md, "Which attack comes next".
#pragma once
#include <limits>

#include "game/base/list.h"
#include "game/world/entity.h"

namespace msr::game {

// Left out: that they take turns, in an order by how far off their targets are (0x0015CF18, 0x0027498C), and how far off that is (0x0015CFA4). @ 0x0015D4F0
class AttackTurns {
 public:
    struct Member {
        static constexpr uint32_t k3dsSize = 0x10;
        static constexpr float kFar = std::numeric_limits<float>::max();
        EntityHandle m_own;                          // +0x00
        float m_distance = kFar;                     // +0x04
        // +0x08 not kept, 1 byte: that it is its turn; and the next one
    };

    void join(CEntity& creature);                    // unless it is there. @ 0x00274AB8
    void leave(const CEntity& creature);             // @ 0x00180B24
    float distance_of(const CEntity& creature) const;   // the most there is for one that isn't there. @ 0x005A4A78

    List<Member> m_members;                          // +0x04
};

AttackTurns& attack_turns();

}  // namespace msr::game
