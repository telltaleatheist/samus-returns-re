// A rock that the Diggernaut makes fall from the ceiling, by its looks a big purple bubble: it hurts whom it meets, can be shot, and bursts a little above the floor. docs/diggernaut.md, "Its rocks".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

// vtable 0x006DFE48
class CCharClassManicMinerBotRockMovement : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x7C;
    static CClass s_class;   // @ 0x0079395C
    static void declare(Declare<CCharClassManicMinerBotRockMovement>& d);   // @ 0x004443C4
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotRockMovement() = default;                 // @ 0x00444480

    StringId m_burst_effect{""};                     // +0x74
    float m_bursts_above = 0;                        // +0x78, the floor
};

// vtable 0x006DB944
class CManicMinerBotRockMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x35C;
    static CClass s_class;   // @ 0x007939DC
    static void declare(Declare<CManicMinerBotRockMovement>&) {}     // @ 0x003F3CE0
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotRockMovement() = default;                          // in 0x003F3794
    void start() override;                                           // @ 0x003F3770
    void pre_begin_play() override;                                  // it decides from now on what a hit does to it. @ 0x003F37F4
    void begin_play() override;                                      // @ 0x003F3DA8
    void renew() override;                                           // @ 0x003F3BB4
    void step(float delta) override;                                 // @ 0x003F3CE4
    void take_step(float delta) override;                            // @ 0x003F3AB4
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // @ 0x003F3BF8
    bool breaks(Hit& hit);                                           // @ 0x003F3910

    // +0x334 not kept, 4 bytes: 50, how far a push goes that nothing gives it
    // +0x348 not kept, 4 bytes: its settings once more
    bool m_can_break = false;                        // +0x34C
    float m_floor = 0;                               // +0x350
    float m_flashes = 0;                             // +0x354, seconds left, after a hit
    float m_flashed_for = 0;                         // +0x358

 private:
    const CCharClassManicMinerBotRockMovement* its_own() const;
    void burst() const;                              // the effect alone. In 0x003F3AB4, 0x003F3BF8 and 0x003F3910
    void flash(bool on) const;                       // white, by a color of its material. @ 0x003F3850
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CManicMinerBotRockMovement* its;
        explicit Rule(CManicMinerBotRockMovement* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks
};

}  // namespace msr::game
