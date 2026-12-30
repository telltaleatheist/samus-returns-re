// What flies after someone: a kind of its own, and a wave of energy made of it. docs/queen.md, "The third weapon".
#pragma once
#include "game/world/projectile_movement.h"

namespace msr::game {

// vtable 0x006CE6B8. Without someone to fly after it is over at once.
class CHomingMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x360;
    static CClass s_class;   // @ 0x00793C00
    static void declare(Declare<CHomingMovement>&) {}                // @ 0x002D6E0C
    const CClass* get_class() const override { return &s_class; }

    CHomingMovement() = default;                                     // @ 0x002D6F6C, with 0x002D6D8C
    void remember_place(float delta) override;                       // and turns to whom it flies after. @ 0x002D6E10
    void go_on(float delta, Vector3& to) override;                   // @ 0x0036AAFC
    bool is_over(float delta) override;                              // or whom it flies after is dead, or can't be hit. @ 0x002D6ECC
    virtual Vector3 target_place() const;                            // vtable +0x134. @ 0x005AA7F4

    float m_away = 0;                                // +0x348, from whom it flies after
    EntityHandle m_target;                           // +0x34C
    StringId m_joint;                                // +0x350, of that one's model; empty: the place where it stands
    Vector3 m_beside{0, 0, 0};                       // +0x354, of that place
};

// vtable 0x006D3548. Nothing stops it but whom it flies after, and it slows down as it comes near.
class CEnergyWaveMovement : public CHomingMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x370;
    static CClass s_class;   // @ 0x007935A0
    static void declare(Declare<CEnergyWaveMovement>&) {}            // @ 0x00365924
    const CClass* get_class() const override { return &s_class; }

    CEnergyWaveMovement() = default;                                 // @ 0x00365AF8, with 0x00365818
    void start() override;                                           // @ 0x00365800
    void remember_place(float delta) override;                       // @ 0x00365928
    HitResult strike(CEntity& whom) override;                        // Left out: the rumble, and "OnCollision". @ 0x003659C4
    bool hit_wall(const Touch&) override { return true; }            // @ 0x003659BC
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // @ 0x00365888

    float m_slowest = 1200;                          // +0x360
    float m_fastest = 1500;                          // +0x364
    float m_slowest_at = 100;                        // +0x368, from whom it flies after
    float m_fastest_from = 700;                      // +0x36C, that much further
};

}  // namespace msr::game
