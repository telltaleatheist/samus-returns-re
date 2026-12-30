// How the Baby Metroid moves: as a creature that is seen from the side, but through all that would stop it, and at a depth of its own. docs/baby.md.
#pragma once
#include "game/world/enemy_movement.h"

namespace msr::game {

// vtable 0x006D6CF0
class CBabyHatchlingMovement : public CSideEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x400;
    static CClass s_class;   // @ 0x00782FD8
    static void declare(Declare<CBabyHatchlingMovement>& d);         // @ 0x003A37D0
    const CClass* get_class() const override { return &s_class; }

    CBabyHatchlingMovement() { stopping = stopping_too = m1C8 = 1; } // @ 0x003A3758
    void step(float delta) override;                                 // the depth goes on. @ 0x003A384C
    void find_ground_height(StepFrame& frame) override;              // that depth. @ 0x003A3718
    bool turns_as_it_moves() const override;                         // @ 0x003A3814

    float m_depth = 170.0f;                          // +0x3F4
    float m_depth_to = 0;                            // +0x3F8, where that goes
    float m_depth_speed = 0;                         // +0x3FC, each second

 private:
    void move_through_level(StepFrame&) override {}                  // nothing stops it. @ 0x003A37CC
};

CBabyHatchlingMovement* baby_movement_of(const CEntity& entity);     // or null

}  // namespace msr::game
