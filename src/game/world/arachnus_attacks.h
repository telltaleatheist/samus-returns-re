// What Arachnus does on his feet: a wave along the ground, three balls of fire, and a jump in which he rolls up and stomps. docs/area2.md, "Arachnus".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/init_selector_attack.h"

namespace msr::game {

// vtable 0x006DF8B0
class CCharClassArachnusEnergyWaveAttack : public CCharClassInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xBC;
    static CClass s_class;   // @ 0x007824C0
    static void declare(Declare<CCharClassArachnusEnergyWaveAttack>&) {}   // @ 0x0043F160
    const CClass* get_class() const override { return &s_class; }

    CCharClassArachnusEnergyWaveAttack() = default;                  // @ 0x0043F164

    StringId m_actor{"arachnusenergywave"};          // +0xAC
    Vector3 m_offset{0, 0, 0};                       // +0xB0, from his mouth
};

// vtable 0x006D9CF0
class CArachnusEnergyWaveAttack : public CInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0078231C
    static void declare(Declare<CArachnusEnergyWaveAttack>&) {}      // @ 0x003CCB10
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003CCEBC
    void begins() override;                                          // he stands still, turned to her. @ 0x003CCDC0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BFFC4
    void event_148() override;                                       // the wave leaves. @ 0x003CCB14

    const CCharClassArachnusEnergyWaveAttack* m_its_own = nullptr;   // +0x20
};

// vtable 0x006DF8D8
class CCharClassArachnusFireSplashAttack : public CCharClassInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xCC;
    static CClass s_class;   // @ 0x0078254C
    static void declare(Declare<CCharClassArachnusFireSplashAttack>&) {}   // @ 0x0043F298
    const CClass* get_class() const override { return &s_class; }

    CCharClassArachnusFireSplashAttack() = default;                  // @ 0x0043F29C

    float m_falls_by = 2400.0f;                      // +0xAC, in a second
    StringId m_actor{"arachnusfiresplash"};          // +0xB0
    Vector3 m_offset{0, 0, 0};                       // +0xB4, from his mouth
    StringId m_end{""};                              // +0xC0, the action after the last one
    // +0xC4 not kept, 4 bytes: 1500, which nothing found reads
    float m_least_speed = 800.0f;                    // +0xC8
};

// vtable 0x006D9D3C
class CArachnusFireSplashAttack : public CInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x007823A8
    static void declare(Declare<CArachnusFireSplashAttack>&) {}      // @ 0x003CCF60
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003CD5A0
    void begins() override;                                          // @ 0x003CD47C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C002C
    void event_148() override;                                       // a ball of fire leaves, so fast that it comes down where she is. @ 0x003CCF64
    void event_142() override;                                       // was that the last? Three at most, and none once she is behind him. @ 0x003CD328

    const CCharClassArachnusFireSplashAttack* m_its_own = nullptr;   // +0x20
    int32_t m_thrown = 0;                            // +0x24
};

// vtable 0x006DDA04
class CCharClassArachnusStompAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x007825D8
    static void declare(Declare<CCharClassArachnusStompAttack>&) {}  // @ 0x0041E160
    const CClass* get_class() const override { return &s_class; }

    CCharClassArachnusStompAttack() = default;                       // @ 0x0041E164

    StringId m_near{""};                             // +0x84, his action when she is near
    StringId m_running{""};                          // +0x88, the same out of a run
    StringId m_running_near{""};                     // +0x8C
    float m_least = -1.0f;                           // +0x90, how far off she must be; below 0: any
    float m_most = -1.0f;                            // +0x94
};

// He jumps and is the ball when he comes down, which then stomps. vtable 0x006D4B00
class CArachnusStompAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x00782434
    static void declare(Declare<CArachnusStompAttack>&) {}           // @ 0x0037EF1C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x0037F3BC
    // Only once he made as many others as he makes before he rolls up; a little farther off too when she is near the end of his path. @ 0x005B8A0C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    void event_148() override;                                       // @ 0x0037EF20
    StringId action(CEntity& own) const override;                    // @ 0x005B8C28
    void distances(int32_t preset, float* least, float* most) const override;   // @ 0x005B8D20

    const CCharClassArachnusStompAttack* m_its_own = nullptr;        // +0x10
};

}  // namespace msr::game
