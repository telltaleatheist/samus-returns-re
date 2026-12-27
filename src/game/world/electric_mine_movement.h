// How an electric mine of an Alpha Metroid moves: it falls, and goes off at whatever it meets. docs/alpha.md, "The mines".
#pragma once
#include <cstdint>

#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

// vtable 0x006DFD64
class CCharClassAlphaElectricMineMovement : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x78;
    static CClass s_class;   // @ 0x00792E80
    static void declare(Declare<CCharClassAlphaElectricMineMovement>& d);   // @ 0x00443D18
    const CClass* get_class() const override { return &s_class; }

    CCharClassAlphaElectricMineMovement() = default;                 // in 0x00443CC8

    float m_blast_radius = 100.0f;                   // +0x74, whom it hurts as it goes off
};

// vtable 0x006DAFA4
class CAlphaElectricMineMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x34C;
    static CClass s_class;   // @ 0x00792DF4
    static void declare(Declare<CAlphaElectricMineMovement>&) {}     // @ 0x003E5154
    const CClass* get_class() const override { return &s_class; }

    CAlphaElectricMineMovement() = default;                          // in 0x003E4F78
    void pre_begin_play() override;                                  // it decides from now on whether a hit breaks it. @ 0x003E4FC4
    void begin_play() override;                                      // @ 0x003E545C
    void renew() override;                                           // @ 0x003E50E4
    bool breaks(Hit& hit);                                           // once no life is left. @ 0x003E5020
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // anyone but who left it, who can be hurt. @ 0x003E5104
    bool hit_blocks(const Touch& touch) override;                    // @ 0x003E516C
    bool hit_wall(const Touch& touch) override;                      // @ 0x003E5158

    // +0x348 not kept, 4 bytes: its settings once more

 private:
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CAlphaElectricMineMovement* its;
        explicit Rule(CAlphaElectricMineMovement* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks

    void go_off(CEntity* whom);                      // it hurts them, and everyone near. @ 0x003E5180
};

}  // namespace msr::game
