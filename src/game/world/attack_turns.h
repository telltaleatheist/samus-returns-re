// The creatures that may attack, how far from their target each is, and who of them waits for its turn: the object at *0x0076F228. docs/attacks.md, "Taking turns".
#pragma once
#include <limits>
#include <vector>

#include "game/base/list.h"
#include "game/world/entity.h"

namespace msr::game {

// Left out: the pause after the attack of one whose AI settings ask for it (their +0xD9, with +0x94 and 0x0027491C, 0x00255EA8); the switch +0x84, with which attacks ask neither for
// a pause nor whether the target can be reached; and another order than by distance (+0x80), which nothing seen gives it. @ 0x0015D4F0
class AttackTurns {
 public:
    struct Member {
        static constexpr uint32_t k3dsSize = 0x10;
        static constexpr float kFar = std::numeric_limits<float>::max();
        EntityHandle m_own;                          // +0x00
        float m_distance = kFar;                     // +0x04
        bool m_has_turn = false;                     // +0x08, it has an attack to come
        // +0x0C not kept, 4 bytes: the next one
    };

    void join(CEntity& creature);                    // unless it is there. @ 0x00274AB8
    void leave(const CEntity& creature);             // @ 0x00180B24
    float distance_of(const CEntity& creature) const;   // the most there is for one that isn't there. @ 0x005A4A78

    void step(float delta);                          // now and then all choose. @ 0x0027498C
    // Those that have none choose an attack, one after the other, by how far off their targets are. @ 0x0015CF18
    void choose();
    static void give_up(CEntity& creature, bool given_up = true);   // its turn, and the attack that it chose. @ 0x002744D4, and 0x00274428 for one that is over

    List<Member> m_members;                          // +0x04
    float m_since = 0;                               // +0x88, seconds
    float m_every = 0.2f;                            // +0x8C, seconds

 private:
    struct Waiting {
        EntityHandle m_own;                          // +0x00
        float m_rank;                                // +0x04
    };

    void look_after_members();                       // @ 0x0015CE68
    void measure();                                  // @ 0x0015CFA4
    std::vector<Waiting> in_order() const;                  // the list at +0x44. @ 0x0015D048
    void has_turn(const CEntity& creature);          // @ 0x0015CDF8
};

AttackTurns& attack_turns();

}  // namespace msr::game
