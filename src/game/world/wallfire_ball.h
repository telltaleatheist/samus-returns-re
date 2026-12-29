// The ball of fire that some wallfires spit: it flies straight on and bursts at whatever it meets. docs/attacks.md, "The wallfire's ball of fire".
#pragma once
#include <cstdint>

#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

// vtable 0x006DB450
class CCharClassWallfireFireBall : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x74;
    static CClass s_class;   // @ 0x007943D0
    static void declare(Declare<CCharClassWallfireFireBall>&) {}     // @ 0x003F2C88
    const CClass* get_class() const override { return &s_class; }

    CCharClassWallfireFireBall() = default;                          // in 0x003F2C3C
};

// vtable 0x006D0FD4
class CWallfireFireBall : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x350;
    static CClass s_class;   // @ 0x00794450
    static void declare(Declare<CWallfireFireBall>& d);              // @ 0x00324C90
    const CClass* get_class() const override { return &s_class; }

    CWallfireFireBall() = default;                                   // in 0x003249AC
    void pre_begin_play() override;                                  // it decides from now on whether a hit breaks it. @ 0x003249FC
    void begin_play() override;                                      // it is heard to burn. @ 0x00324F04
    void renew() override;                                           // @ 0x00324C08
    void step(float delta) override;                                 // @ 0x00324D48
    bool breaks(Hit& hit);                                           // whatever hits it. @ 0x00324A58
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // @ 0x00324C40
    bool hit_blocks(const Touch& touch) override;                    // it does nothing to them. @ 0x00324D18
    bool hit_wall(const Touch& touch) override;                      // not as long as it goes through them. @ 0x00324CCC

    float m_burst_radius = 100.0f;                   // +0x348, which nothing found reads; the file's usual one is 60
    float m_through_walls = 0;                       // +0x34C, seconds left

 private:
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CWallfireFireBall* its;
        explicit Rule(CWallfireFireBall* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks

    void leave_mouth();                              // as each flight begins. In 0x00324C08 and 0x00324F04
    // It is seen, thrown back from what it met or, `goes_on`, along its way, and its script is told. @ 0x00324D70
    void show_burst(const Contact& contact, bool goes_on);
};

}  // namespace msr::game
