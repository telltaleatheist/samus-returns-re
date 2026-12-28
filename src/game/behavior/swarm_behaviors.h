// The nodes of behavior trees of the creatures that are a swarm: what they ask, how their mist comes and goes, and that the leeches go over to Samus. docs/fleech-swarm.md.
#pragma once
#include "game/base/string_id.h"
#include "game/behavior/behaviors.h"

namespace msr::game {

struct HeldEffect;

// It is deleted before the next step. vtable 0x006E1810
class CIsMarkedToDelete : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077F200
    static void declare(Declare<CIsMarkedToDelete>&) {}              // @ 0x00280D60
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00280D64
};

// vtable 0x006E1548
class CIsPlayerInWater : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x007802DC
    static void declare(Declare<CIsPlayerInWater>&) {}               // @ 0x0027E0DC
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0027E0E0
};

// Where it stands is in view. vtable 0x006E1A6C
class CIsEntityInFrustum : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00780250
    static void declare(Declare<CIsEntityInFrustum>& d);             // @ 0x00282F6C
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00282FCC

    bool m_target = false;                           // +0x1B, where its target does
};

// One of its effects has particles born from now on, or no more. vtable 0x006E2940
class CParticleEnableEmission : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077D128
    static void declare(Declare<CParticleEnableEmission>& d);        // @ 0x00290004
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x00290158
    BehaviorStatus run(float delta) override;                        // fails without that effect. @ 0x0028FFB0
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028FFFC

    StringId m_name{""};                             // +0x18
    bool m_on = true;                                // +0x1C
    bool m_then_off = true;                          // +0x1D, the effect is off after the last
    bool m_waits = true;                             // +0x1E, for the last
    // +0x1F not kept, 1 byte: that there is one
    HeldEffect* m_effect = nullptr;                  // +0x20
};

// The leeches go over to its target: its own mist ends, and with that itself. vtable 0x006E2B48
class CFleechSwarmDamageAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0077E634
    static void declare(Declare<CFleechSwarmDamageAction>& d);       // @ 0x00290D54
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x00290E68
    BehaviorStatus run(float delta) override;                        // @ 0x00290D00
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00290D4C
    void ends(BehaviorStatus how) override;                          // it dies and goes. @ 0x00290DF8

    // +0x18 not kept, 4 bytes: its target
    float m_damage = 15.0f;                          // +0x1C, which nothing reads, nor the next: her part has numbers of its own
    float m_every = 0.5f;                            // +0x20
    // +0x24 not kept, 4 bytes: the target's part for them
};

}  // namespace msr::game
