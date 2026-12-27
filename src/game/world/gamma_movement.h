// How a Gamma Metroid moves. docs/gamma.md.
#pragma once
#include <cstdint>

#include "game/collision/mover.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

// vtable 0x006D8074
class CCharClassGammaMovement : public CCharClassEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x108;
    static CClass s_class;   // @ 0x0078579C
    static void declare(Declare<CCharClassGammaMovement>& d);        // @ 0x003B5BB8
    const CClass* get_class() const override { return &s_class; }

    StringId frozen_relax{"frozenrelax"};            // +0xEC, the names of its actions on the ground while it is frozen
    StringId frozen_front{"frozenwalk"};             // +0xF0
    StringId frozen_back{"frozenback"};              // +0xF4
    StringId frozen_front_begins{"frozenwalkinit"};  // +0xF8
    StringId frozen_back_begins{"frozenbackinit"};   // +0xFC
    StringId frozen_front_ends{"frozenwalkend"};     // +0x100
    StringId frozen_back_ends{"frozenbackend"};      // +0x104
};

// Its front met something, and `whom` hears of it, but not of what is flat under that. @ 0x002BD4F0
bool front_touched(MoveListener& whom, const Touch& touch, const MoveRound& round);

// vtable 0x006CD91C
class CGammaMovement : public CEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x40C;
    static CClass s_class;   // @ 0x00785960
    static void declare(Declare<CGammaMovement>&) {}                 // @ 0x002BD4EC
    const CClass* get_class() const override { return &s_class; }

    // One that falls and meets a wall falls on beside it. @ 0x002BD204
    bool touched(const Touch& touch, const MoveRound& round) override;

 protected:
    // In its walking state: other actions while it is frozen. @ 0x0041C068, made by 0x002BD458
    ActionAsked walking_action() override;
    void move_front(StepFrame& frame, MoveState& state) override;    // @ 0x002BD584
};

}  // namespace msr::game
