// What an Omega Metroid does with the whole of its arena: it beats the floor, and stalactites come down; and it lets a pool of plasma spread over the floor. docs/omega.md, "The stalactites and the pool".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/init_selector_attack.h"
#include "game/world/item_life.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

class COmegaAIComponent;

// vtable 0x006DFE90
class CCharClassOmegaStalactiteWaveAttack : public CCharClassInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xBC;
    static CClass s_class;   // @ 0x00788704
    static void declare(Declare<CCharClassOmegaStalactiteWaveAttack>&) {}   // @ 0x00444A08
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaStalactiteWaveAttack() = default;                 // @ 0x00444A0C

    StringId m_end{""};                              // +0xAC, the action after it
    float m_seconds = 12.0f;                         // +0xB0, that it lasts
    float m_between = 0.5f;                          // +0xB4, seconds from one stalactite to the next
    // +0xB8 not kept, 4 bytes: a number, 3 at first and 2 for the Omega, which nothing found reads
};

// vtable 0x006DEA54
class CCharClassOmegaPlasmaPoolAttack : public CCharClassOmegaStalactiteWaveAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xC4;
    static CClass s_class;   // @ 0x007885EC
    static void declare(Declare<CCharClassOmegaPlasmaPoolAttack>&) {}   // @ 0x0042FEF4
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaPlasmaPoolAttack() = default;                     // @ 0x0042FEF8

    float m_fast = 750.0f;                           // +0xBC, how fast the pool spreads
    float m_most = 2000.0f;                          // +0xC0, and how far at most, to each side
};

// vtable 0x006DBBF0
class COmegaStalactiteWaveAttack : public CInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x00788BF0
    static void declare(Declare<COmegaStalactiteWaveAttack>&) {}     // @ 0x003F634C
    const CClass* get_class() const override { return &s_class; }

    COmegaStalactiteWaveAttack() = default;                          // @ 0x003F65F8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003F65C0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C2DAC, and the pool's 0x005BC47C
    void begins() override;                                          // @ 0x003F6520
    void step(float delta) override;                                 // until its time is over, or Samus leaves the arena. @ 0x003F6390
    void event_148() override;                                       // from now on they fall. @ 0x003F6350

    const CCharClassOmegaStalactiteWaveAttack* m_its_wave = nullptr;   // +0x34
    bool m_is_over = false;                          // +0x20, its last action has begun
    float m_for = 0;                                 // +0x24, seconds since it began
    bool m_they_fall = false;                        // +0x28
    float m_since_last = 0;                          // +0x2C, seconds since the last of them
    float m_longer = 0;                              // +0x30, seconds more, as it jumps back first

 private:
    void drop();                                     // one stalactite. @ 0x005C2DF0
    int32_t next_place(const COmegaAIComponent& ai, float left, float right) const;   // of those along the ceiling. In 0x005C2DF0
};

// Whoever stands on the floor within the pool is hurt. Stalactites fall meanwhile too. vtable 0x006D744C
class COmegaPlasmaPoolAttack : public COmegaStalactiteWaveAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    static CClass s_class;   // @ 0x00788AD8
    static void declare(Declare<COmegaPlasmaPoolAttack>&) {}         // @ 0x003ABF98
    const CClass* get_class() const override { return &s_class; }

    COmegaPlasmaPoolAttack() = default;                              // @ 0x003AC590
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003AC558
    void begins() override;                                          // @ 0x003AC534
    void step(float delta) override;                                 // @ 0x003ABF9C

    const CCharClassOmegaPlasmaPoolAttack* m_its_pool = nullptr;     // +0x4C
    float m_far = 0;                                 // +0x38, how far it has spread
    // +0x3C not kept, 1 byte: whether its action pours, which nothing found reads
    Vector3 m_middle{0, 0, 0};                       // +0x40

 private:
    void find_middle();                              // where its mouth points to. In 0x003ABF9C
};

// A stalactite: it comes out of the ceiling and stops, and then it falls. While it comes out nothing can hit it. vtable 0x006D4434
class CStalactiteMovement : public CProjectileMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x34C;
    static CClass s_class;   // @ 0x0079422C
    static void declare(Declare<CStalactiteMovement>&) {}            // @ 0x00370920
    const CClass* get_class() const override { return &s_class; }

    CStalactiteMovement() { m_faces_way = false; }                   // in 0x003705F8
    ~CStalactiteMovement() override;                                 // @ 0x00370B1C
    void pre_begin_play() override;                                  // it decides from now on what a hit does to it. @ 0x003707F0
    void begin_play() override;                                      // its Omega counts it. @ 0x00370AC8
    void renew() override;                                           // @ 0x00370850
    void put_away() override;                                        // and no more. @ 0x00370874
    void take_step(float delta) override;                            // @ 0x00370788
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // @ 0x003708C8
    bool hit_blocks(const Touch&) override { return false; }         // it falls through them. @ 0x00370AC0
    bool hit_wall(const Touch& touch) override;                      // @ 0x00370924
    bool breaks(Hit& hit);                                           // @ 0x0037064C

    bool m_comes_out = true;                         // +0x348

 private:
    COmegaAIComponent* omega() const;
    // In the original its life part keeps the object and the function.
    struct Rule : BreakRule {
        CStalactiteMovement* its;
        explicit Rule(CStalactiteMovement* its) : its(its) {}
        bool breaks(Hit& hit) override { return its->breaks(hit); }
    };
    Rule m_rule{this};                               // ours alone: what its life part asks
};

}  // namespace msr::game
