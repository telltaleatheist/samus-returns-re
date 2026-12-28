// What Arachnus sends at Samus: the wave that runs along the ground, and the fire that falls in a curve and spreads where it lands. docs/area2.md, "Arachnus".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

// It passes through all whom it hurts, and ends at a wall or behind the end of his arena. vtable 0x006DBF74
class CArachnusEnergyWaveMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x350;
    static CClass s_class;   // @ 0x0079300C
    static void declare(Declare<CArachnusEnergyWaveMovement>&) {}    // @ 0x003FC788
    const CClass* get_class() const override { return &s_class; }

    CArachnusEnergyWaveMovement() { m_faces_way = false; }           // in 0x003FC67C
    void start() override;                                           // @ 0x003FC664
    void renew() override;                                           // @ 0x003FC6D8
    void step(float delta) override;                                 // @ 0x003FC794
    HitResult strike(CEntity& whom) override;                        // @ 0x003FC8AC
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // @ 0x003FC6F8
    bool hit_wall(const Touch&) override { return true; }            // which ends it. @ 0x003FC78C

    float m_fades_at = 0;                            // +0x348, the end of the arena: no more of it is seen to rise
    float m_ends_at = 0;                             // +0x34C, a little behind that: it hurts no more, and goes
};

// vtable 0x006DCC30
class CCharClassArachnusFireSplash : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00793124
    static void declare(Declare<CCharClassArachnusFireSplash>& d);   // @ 0x0040F75C
    const CClass* get_class() const override { return &s_class; }

    CCharClassArachnusFireSplash() = default;                        // in 0x0040F6E4

    float m_blast_radius = 60.0f;                    // +0x74, whom it hurts as it bursts. @ 0x005E7B6C, 0x005E7B74
    bool m_spreads = true;                           // +0x78, on the ground. @ 0x005E7B4C, 0x005E7B54
    float m_spreads_to = 50.0f;                      // +0x7C, to both sides; the file's usual one is 75. @ 0x005E7B7C, 0x005E7B84
    float m_spreads_for = 0.2f;                      // +0x80, seconds until it is as wide as that; the file's 0.15. @ 0x005E7B8C, 0x005E7B94
    float m_burns_for = 1.0f;                        // +0x84, seconds after that; the file's 0.5. @ 0x005E7B5C, 0x005E7B64
};

// vtable 0x006D2CF8
class CArachnusFireSplash : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x408;
    static CClass s_class;   // @ 0x00793098
    static void declare(Declare<CArachnusFireSplash>& d);            // @ 0x00354D8C
    const CClass* get_class() const override { return &s_class; }

    CArachnusFireSplash() = default;                                 // @ 0x00355268
    void pre_begin_play() override;                                  // it decides from now on whether a hit breaks it. @ 0x003549CC
    void renew() override;                                           // @ 0x00354B3C
    void take_step(float delta) override;                            // @ 0x00354B2C
    bool breaks(Hit& hit);                                           // once no life is left. @ 0x00354A2C
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // anyone but who threw it, who can be hurt. @ 0x00354B78
    bool hit_blocks(const Touch& touch) override;                    // @ 0x00354EF4
    bool hit_wall(const Touch& touch) override;                      // on flat ground it goes on as fire there. @ 0x00354DE8

    float m_burnt_for = 0;                           // +0x348, seconds on the ground
    Vector3 m_burns_at{0, 0, 0};                     // +0x34C
    // +0x358 not kept, 168 bytes: a machine of three states; the first only leads to the second in the same step
    bool m_burns = false;                            // ours alone: that it is in the third
    StringId m_floor_effect{""};                     // +0x400, what shows as it lands
    // +0x404 not kept, 4 bytes: its settings once more

 private:
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CArachnusFireSplash* its;
        explicit Rule(CArachnusFireSplash* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks

    void burst(CEntity* whom, const Touch& touch);   // it hurts them, and everyone near. @ 0x00354F0C
    void burn(float delta);                          // @ 0x00354BE0
    const CCharClassArachnusFireSplash* its() const { return dynamic_cast<const CCharClassArachnusFireSplash*>(settings); }
};

}  // namespace msr::game
