// How the electric mines of Alpha Metroids move: the small ones fall, and go off at whatever they meet. The giant one falls to the ground and electrifies it. docs/alpha.md, "The mines".
#pragma once
#include <cstdint>

#include "game/collision/shape.h"
#include "game/world/electric_area.h"
#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

class CBaseAlphaAIComponent;

// What the life part of a mine asks; there the original keeps the object and the function.
struct MineRule : BreakRule {
    CProjectileMovement* its;
    explicit MineRule(CProjectileMovement* its) : its(its) {}
    bool breaks(Hit& hit) override;                  // once no life is left. @ 0x003E5020, 0x0042DF7C
};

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
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // anyone but who left it, who can be hurt. @ 0x003E5104
    bool hit_blocks(const Touch& touch) override;                    // @ 0x003E516C
    bool hit_wall(const Touch& touch) override;                      // @ 0x003E5158

    // +0x348 not kept, 4 bytes: its settings once more

 private:
    MineRule m_rule{this};                           // ours alone: what its life part asks

    void go_off(CEntity* whom);                      // it hurts them, and everyone near. @ 0x003E5180
};

// vtable 0x006E02A8
class CCharClassAlphaGiantElectricMineMovement : public CCharClassProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x78;
    static CClass s_class;   // @ 0x00792F8C
    static void declare(Declare<CCharClassAlphaGiantElectricMineMovement>& d);   // @ 0x00516FD8
    const CClass* get_class() const override { return &s_class; }

    CCharClassAlphaGiantElectricMineMovement() = default;            // in 0x00516F88

    float m_blast_radius = 100.0f;                   // +0x74, which nothing asks for
};

// It falls as far as the ground that was under who left it, and there the ground is electric for a moment. vtable 0x006DE6E0
class CAlphaGiantElectricMineMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x390;
    static CClass s_class;   // @ 0x00792F00
    static void declare(Declare<CAlphaGiantElectricMineMovement>&) {}   // @ 0x0042E578
    const CClass* get_class() const override { return &s_class; }

    CAlphaGiantElectricMineMovement() = default;                     // @ 0x0042E878
    void pre_begin_play() override;                                  // @ 0x0042DF20
    void begin_play() override;                                      // the camera follows it from now on. @ 0x0042E7FC
    void renew() override;                                           // @ 0x0042E2F0
    void put_away() override;                                        // the ground is as before. @ 0x0042E37C
    void take_step(float delta) override;                            // @ 0x0042E03C
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // as the small ones, but for the others near. @ 0x0042E45C
    bool hit_blocks(const Touch&) override { return false; }         // @ 0x0042E584
    bool hit_wall(const Touch&) override { return true; }            // @ 0x0042E57C

    // +0x348 not kept, 4 bytes: its settings once more
    bool m_has_floor = false;                        // +0x34C
    float m_floor = 0;                               // +0x350, how high that is
    ElectricArea m_area;                             // +0x354
    float m_goes_after = 1.0f;                       // +0x388, seconds that the ground is electric
    bool m_is_down = false;                          // +0x38C

 private:
    MineRule m_rule{this};                           // ours alone: what its life part asks
    CBaseAlphaAIComponent* who_left_it() const;
};

}  // namespace msr::game
