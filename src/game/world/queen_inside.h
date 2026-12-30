// What the ball lays inside the Metroid Queen, and what the Beam Burst would fire there. docs/queen.md, "Inside her".
#pragma once
#include "game/world/bomb_movement.h"
#include "game/world/homing_movement.h"

namespace msr::game {

// vtable 0x006D13F4
class CBombQueenMovement : public CBombMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x2E8;
    static CClass s_class;   // @ 0x00793270
    static void declare(Declare<CBombQueenMovement>&) {}             // @ 0x00329B28
    const CClass* get_class() const override { return &s_class; }

    CBombQueenMovement() = default;                                  // in 0x00329994
    void renew() override;                                           // @ 0x00329B04
    void turned_on() override;                                       // whether it is at her heart, as the ball's action says then. @ 0x00329D00
    void take_step(float delta) override;                            // @ 0x003299EC
    void where_laid(const CEntity& by, Vector3* at, Vector3* angles) const override;   // @ 0x00329B2C

    bool m_hurts_her = false;                        // +0x2E0, it didn't yet
    float m_since = 0;                               // +0x2E4, seconds since it went off
};

// vtable 0x006D8560
class CPowerBombQueenMovement : public CPowerBombMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x2F8;
    static CClass s_class;   // @ 0x007932FC
    static void declare(Declare<CPowerBombQueenMovement>&) {}        // @ 0x003B8C44
    const CClass* get_class() const override { return &s_class; }

    CPowerBombQueenMovement() = default;                             // in 0x003B8AC8
    void renew() override;                                           // @ 0x003B8C2C
    void turned_on() override;                                       // @ 0x003B8E1C
    void take_step(float delta) override;                            // @ 0x003B8B14
    void where_laid(const CEntity& by, Vector3* at, Vector3* angles) const override;   // @ 0x003B8C48

    bool m_hurts_her = false;                        // +0x2F4, it didn't yet
};

// vtable 0x006D9594. Never fired; preserved: no gun of the original names the actor that has it. It leaves the ball's mouth as the ball's own action moves,
// three times as fast, and then flies to a place in her.
class CEnergyWaveQueenMovement : public CEnergyWaveMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x378;
    static CClass s_class;   // @ 0x0079362C
    static void declare(Declare<CEnergyWaveQueenMovement>&) {}       // @ 0x003C7AC4
    const CClass* get_class() const override { return &s_class; }

    CEnergyWaveQueenMovement() = default;                            // in 0x003C77E8
    void renew() override;                                           // @ 0x003C7840
    void remember_place(float delta) override;                       // near that place it hits her and is gone. @ 0x003C7AC8
    void go_on(float delta, Vector3& to) override;                   // @ 0x003C7864
    HitResult strike(CEntity& whom) override;                        // Left out: the rumble, and "OnCollision". @ 0x003C7C04
    bool is_over(float delta) override;                              // not while the ball is inside and whom it flies after lives. @ 0x003C7B78
    Vector3 target_place() const override;                           // @ 0x005BF628

    bool m_leaves_ball = true;                       // +0x370
    float m_ahead = -1.0f;                           // +0x374, seconds of the ball's action; below 0: not begun
};

}  // namespace msr::game
